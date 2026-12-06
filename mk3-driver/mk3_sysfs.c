// mk3_sysfs.c - user-space interface on the misc device "mk3":
//
//   /sys/devices/virtual/mk3/... (attributes)
//   config     (write)  versioned binary config blob -> atomic swap
//   led_state  (read)   current 62+41 byte LED state the driver would send
//   idle_ms    (read)   ms since the last decoded input event
//   strike_threshold (rw) 12-bit value below which strikes are dropped
//                          as crosstalk; 0 disables the filter
//   override   (write)  "1"/"0": screensaver LED override hold
//   frame      (write)  103-byte LED frame honored while override is on
#include <linux/module.h>
#include <linux/miscdevice.h>
#include <linux/sysfs.h>
#include <linux/jiffies.h>

#include "mk3.h"

static struct mk3_device *g_sysfs_mk3;

/* config push: validate magic/version/size, swap under the state lock */
static ssize_t config_write(struct file *f, struct kobject *kobj,
                                const struct bin_attribute *attr, char *buf,
                                loff_t off, size_t count)
{
    struct mk3_device *mk3 = g_sysfs_mk3;
    const struct mk3_cfg_blob *blob = (const struct mk3_cfg_blob *)buf;

    if (!mk3 || off != 0)
        return -EINVAL;
    if (!mk3_cfg_blob_valid(blob, count))
        return -EINVAL;
    mk3_config_apply(mk3, blob);
    return count;
}
static BIN_ATTR_WO(config, sizeof(struct mk3_cfg_blob));

/* current resolved LED state (62 bytes r80 + 41 bytes r81) */
static ssize_t led_state_read(struct file *f, struct kobject *kobj,
                                  const struct bin_attribute *attr, char *buf,
                                  loff_t off, size_t count)
{
    struct mk3_device *mk3 = g_sysfs_mk3;
    struct mk3_led_state core;
    struct mk3_cfg_blob *cfg;
    uint8_t pressed[(MK3_CONTROL_COUNT + 7) / 8];
    unsigned long flags;
    int strip_pos;
    size_t total = 62 + 41;

    if (!mk3)
        return -ENODEV;
    if (off < 0 || off >= total || count == 0)
        return 0;
    if (off + count > total)
        count = total - off;

    spin_lock_irqsave(&mk3->state_lock, flags);
    cfg = kmalloc(sizeof *cfg, GFP_ATOMIC);
    if (!cfg) {
        spin_unlock_irqrestore(&mk3->state_lock, flags);
        return -ENOMEM;
    }
    memcpy(cfg, &mk3->cfg, sizeof *cfg);
    memcpy(pressed, mk3->pressed, sizeof pressed);
    strip_pos = mk3->strip_touched ? mk3->strip_pos : -1;
    spin_unlock_irqrestore(&mk3->state_lock, flags);
    mk3_resolve_leds(cfg, pressed, 1, strip_pos, &core);
    kfree(cfg);

    memcpy(buf, ((uint8_t *)core.r80) + off, count);
    return count;
}
static BIN_ATTR_RO(led_state, 62 + 41);

static ssize_t idle_ms_show(struct device *dev,
                                struct device_attribute *attr, char *buf)
{
    struct mk3_device *mk3 = g_sysfs_mk3;
    unsigned long ms;

    if (!mk3)
        return -ENODEV;
    ms = jiffies_delta_to_msecs((long)(jiffies - mk3->last_input_jiffies));
    return sysfs_emit(buf, "%lu\n", ms);
}
static DEVICE_ATTR_RO(idle_ms);

/* crosstalk filter: strikes with a 12-bit value below this are dropped
 * (pad bleed from hard hits on neighbours). 0 disables the filter. */
static ssize_t strike_threshold_show(struct device *dev,
                                        struct device_attribute *attr,
                                        char *buf)
{
    struct mk3_device *mk3 = g_sysfs_mk3;
    unsigned long flags;
    uint16_t v;

    if (!mk3)
        return -ENODEV;
    spin_lock_irqsave(&mk3->state_lock, flags);
    v = mk3->strike_threshold;
    spin_unlock_irqrestore(&mk3->state_lock, flags);
    return sysfs_emit(buf, "%u\n", v);
}

static ssize_t strike_threshold_store(struct device *dev,
                                         struct device_attribute *attr,
                                         const char *buf, size_t count)
{
    struct mk3_device *mk3 = g_sysfs_mk3;
    unsigned long flags;
    u16 v;
    int ret;

    if (!mk3)
        return -ENODEV;
    ret = kstrtou16(buf, 0, &v);
    if (ret)
        return ret;
    spin_lock_irqsave(&mk3->state_lock, flags);
    mk3->strike_threshold = v;
    spin_unlock_irqrestore(&mk3->state_lock, flags);
    return count;
}
static DEVICE_ATTR_RW(strike_threshold);

/* "1"/"0" holds/releases the screensaver LED override */
static ssize_t override_store(struct device *dev,
                                  struct device_attribute *attr,
                                  const char *buf, size_t count)
{
    struct mk3_device *mk3 = g_sysfs_mk3;
    unsigned long flags;
    bool on;
    int ret;

    if (!mk3)
        return -ENODEV;
    ret = kstrtobool(buf, &on);
    if (ret)
        return ret;
    spin_lock_irqsave(&mk3->state_lock, flags);
    mk3->override = on;
    spin_unlock_irqrestore(&mk3->state_lock, flags);
    mk3_leds_schedule(mk3);
    return count;
}
static DEVICE_ATTR_WO(override);

/* raw LED frame (62 r80 + 41 r81 bytes) honored while override is on */
static ssize_t frame_write(struct file *f, struct kobject *kobj,
                               const struct bin_attribute *attr, char *buf,
                               loff_t off, size_t count)
{
    struct mk3_device *mk3 = g_sysfs_mk3;
    unsigned long flags;

    if (!mk3 || off != 0)
        return -EINVAL;
    if (count != 62 + 41)
        return -EINVAL;
    spin_lock_irqsave(&mk3->state_lock, flags);
    memcpy(mk3->frame, buf, 62 + 41);
    spin_unlock_irqrestore(&mk3->state_lock, flags);
    mk3_leds_schedule(mk3);
    return count;
}
static BIN_ATTR_WO(frame, 62 + 41);

static struct attribute *mk3_attrs[] = {
    &dev_attr_idle_ms.attr,
    &dev_attr_override.attr,
    &dev_attr_strike_threshold.attr,
    NULL,
};
static const struct attribute_group mk3_attr_group = {
    .attrs = mk3_attrs,
    .bin_attrs = (const struct bin_attribute * const[]) {
        &bin_attr_config,
        &bin_attr_led_state,
        &bin_attr_frame,
        NULL,
    },
};

static const struct attribute_group *mk3_groups[] = {
    &mk3_attr_group,
    NULL,
};

int mk3_sysfs_init(struct mk3_device *mk3)
{
    int ret;

    g_sysfs_mk3 = mk3;
    /* base modes stay within the sysfs 0664 mask (larger modes WARN);
     * the udev rule chmods the attributes world-writable for mk3-gui */
    bin_attr_config.attr.mode = 0200;
    bin_attr_led_state.attr.mode = 0400;
    bin_attr_frame.attr.mode = 0200;
    dev_attr_idle_ms.attr.mode = 0400;
    dev_attr_override.attr.mode = 0200;
    mk3->misc.minor = MISC_DYNAMIC_MINOR;
    mk3->misc.name = "mk3";
    mk3->misc.groups = mk3_groups;
    ret = misc_register(&mk3->misc);
    if (ret)
        return ret;
    mk3->misc_added = true;
    return 0;
}

void mk3_sysfs_exit(struct mk3_device *mk3)
{
    if (mk3->misc_added) {
        misc_deregister(&mk3->misc);
        mk3->misc_added = false;
    }
    g_sysfs_mk3 = NULL;
}
