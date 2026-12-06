// tray_icon.cpp - StatusNotifierItem over the C GDBus API (stable across
// giomm versions): owns org.kde.StatusNotifierItem-<pid>-1, exports the item
// object + a DBusMenu (Show/Quit), registers with org.kde.StatusNotifierWatcher.
#include "tray_icon.hpp"

#include <gio/gio.h>
#include <unistd.h>
#include <cstring>
#include <string>

namespace mk3 {

static const char* kSniXml = R"xml(
<node>
  <interface name="org.kde.StatusNotifierItem">
    <method name="Activate"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
    <method name="SecondaryActivate"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
    <property name="Category" type="s" access="read"/>
    <property name="Id" type="s" access="read"/>
    <property name="Title" type="s" access="read"/>
    <property name="Status" type="s" access="read"/>
    <property name="IconName" type="s" access="read"/>
    <property name="AttentionIconName" type="s" access="read"/>
    <property name="OverlayIconName" type="s" access="read"/>
    <property name="ToolTip" type="(sa(iiay)ss)" access="read"/>
    <property name="Menu" type="o" access="read"/>
    <signal name="NewTitle"/>
    <signal name="NewIcon"/>
    <signal name="NewStatus"><arg type="s"/></signal>
  </interface>
</node>
)xml";

static const char* kMenuXml = R"xml(
<node>
  <interface name="com.canonical.dbusmenu">
    <method name="GetLayout">
      <arg type="i" direction="in"/><arg type="i" direction="in"/><arg type="as" direction="in"/>
      <arg type="u" direction="out"/><arg type="(ia{sv}a(ia{sv}as))" direction="out"/>
    </method>
    <method name="GetGroupProperties">
      <arg type="ai" direction="in"/><arg type="as" direction="in"/>
      <arg type="a(ia{sv})" direction="out"/>
    </method>
    <method name="GetProperty">
      <arg type="i" direction="in"/><arg type="s" direction="in"/>
      <arg type="v" direction="out"/>
    </method>
    <method name="Event">
      <arg type="i" direction="in"/><arg type="s" direction="in"/>
      <arg type="v" direction="in"/><arg type="u" direction="in"/>
    </method>
    <method name="AboutToShow"><arg type="i" direction="in"/><arg type="b" direction="out"/></method>
    <property name="Version" type="i" access="read"/>
  </interface>
</node>
)xml";

// ---------------- StatusNotifierItem object ----------------

static void sni_method(GDBusConnection*, const gchar*, const gchar*,
                       const gchar*, const gchar* method_name,
                       GVariant*, GDBusMethodInvocation* inv, gpointer user)
{
    auto* self = static_cast<tray_icon*>(user);
    if (g_strcmp0(method_name, "Activate") == 0 ||
        g_strcmp0(method_name, "SecondaryActivate") == 0) {
        self->signal_show().emit();
        g_dbus_method_invocation_return_value(inv, nullptr);
    } else {
        g_dbus_method_invocation_return_dbus_error(inv,
            "org.freedesktop.DBus.Error.UnknownMethod", "unknown method");
    }
}

static GVariant* sni_get_prop(GDBusConnection*, const gchar*, const gchar*,
                              const gchar*, const gchar* prop,
                              GError**, gpointer)
{
    if (g_strcmp0(prop, "Category") == 0)   return g_variant_new_string("Hardware");
    if (g_strcmp0(prop, "Id") == 0)         return g_variant_new_string("mk3-gui");
    if (g_strcmp0(prop, "Title") == 0)      return g_variant_new_string("mk3-gui");
    if (g_strcmp0(prop, "Status") == 0)     return g_variant_new_string("Active");
    if (g_strcmp0(prop, "IconName") == 0)   return g_variant_new_string("input-gaming");
    if (g_strcmp0(prop, "AttentionIconName") == 0) return g_variant_new_string("");
    if (g_strcmp0(prop, "OverlayIconName") == 0)   return g_variant_new_string("");
    if (g_strcmp0(prop, "Menu") == 0)       return g_variant_new_object_path("/MenuBar");
    if (g_strcmp0(prop, "ToolTip") == 0) {
        // (sa(iiay)ss): icon-name, icon pixmaps array, title, description
        GVariantBuilder arr;
        g_variant_builder_init(&arr, G_VARIANT_TYPE("a(iiay)"));
        return g_variant_new("(s@a(iiay)ss)", "", g_variant_builder_end(&arr),
                             "mk3-gui", "Maschine MK3 driver");
    }
    return nullptr;
}

// ---------------- DBusMenu object (Show=1, Quit=2) ----------------

static GVariant* build_menu_item(int id, const char* label)
{
    GVariantBuilder item, props;
    g_variant_builder_init(&props, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&props, "{sv}", "label", g_variant_new_string(label));
    g_variant_builder_add(&props, "{sv}", "enabled", g_variant_new_boolean(TRUE));
    g_variant_builder_init(&item, G_VARIANT_TYPE("(ia{sv}as)"));
    g_variant_builder_add(&item, "i", id);
    g_variant_builder_add_value(&item, g_variant_builder_end(&props));
    g_variant_builder_add_value(&item, g_variant_new_strv(nullptr, 0));  // no children
    return g_variant_builder_end(&item);
}

static GVariant* build_layout()
{
    GVariantBuilder children, root_props, root;
    g_variant_builder_init(&children, G_VARIANT_TYPE("a(ia{sv}as)"));
    g_variant_builder_add_value(&children, build_menu_item(1, "Show"));
    g_variant_builder_add_value(&children, build_menu_item(2, "Quit"));
    g_variant_builder_init(&root_props, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&root_props, "{sv}", "type", g_variant_new_string("standard"));
    g_variant_builder_add(&root_props, "{sv}", "children-display", g_variant_new_string("submenu"));
    g_variant_builder_init(&root, G_VARIANT_TYPE("(ia{sv}a(ia{sv}as))"));
    g_variant_builder_add(&root, "i", 0);
    g_variant_builder_add_value(&root, g_variant_builder_end(&root_props));
    g_variant_builder_add_value(&root, g_variant_builder_end(&children));
    return g_variant_builder_end(&root);
}

static void menu_method(GDBusConnection*, const gchar*, const gchar*,
                        const gchar*, const gchar* method_name,
                        GVariant* params, GDBusMethodInvocation* inv, gpointer user)
{
    auto* self = static_cast<tray_icon*>(user);
    if (g_strcmp0(method_name, "GetLayout") == 0) {
        g_dbus_method_invocation_return_value(inv,
            g_variant_new("(u@(ia{sv}a(ia{sv}as)))", 2, build_layout()));
    } else if (g_strcmp0(method_name, "Event") == 0) {
        int32_t id = 0;
        g_variant_get_child(params, 0, "i", &id);
        if (id == 1) self->signal_show().emit();
        else if (id == 2) self->signal_quit().emit();
        g_dbus_method_invocation_return_value(inv, nullptr);
    } else if (g_strcmp0(method_name, "AboutToShow") == 0) {
        g_dbus_method_invocation_return_value(inv, g_variant_new("(b)", FALSE));
    } else if (g_strcmp0(method_name, "GetGroupProperties") == 0) {
        g_dbus_method_invocation_return_value(inv,
            g_variant_new("(a(ia{sv}))", nullptr));
    } else {
        g_dbus_method_invocation_return_dbus_error(inv,
            "org.freedesktop.DBus.Error.UnknownMethod", "unknown method");
    }
}

static GVariant* menu_get_prop(GDBusConnection*, const gchar*, const gchar*,
                               const gchar*, const gchar* prop,
                               GError**, gpointer)
{
    if (g_strcmp0(prop, "Version") == 0)
        return g_variant_new_int32(2);
    return nullptr;
}

// ---------------- tray_icon ----------------

struct tray_icon::priv {
    GDBusConnection* conn = nullptr;
    guint owner = 0;
    guint sni_reg = 0;
    guint menu_reg = 0;
};

tray_icon::tray_icon() : p_(new priv) {}
tray_icon::~tray_icon()
{
    if (p_->conn) {
        if (p_->sni_reg) g_dbus_connection_unregister_object(p_->conn, p_->sni_reg);
        if (p_->menu_reg) g_dbus_connection_unregister_object(p_->conn, p_->menu_reg);
        if (p_->owner) g_bus_unown_name(p_->owner);
        g_object_unref(p_->conn);
    }
    delete p_;
}

bool tray_icon::init()
{
    GError* err = nullptr;
    p_->conn = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &err);
    if (!p_->conn) {
        g_warning("mk3-gui: no session bus for tray icon: %s", err->message);
        g_clear_error(&err);
        return false;
    }

    std::string name = "org.kde.StatusNotifierItem-" + std::to_string(getpid()) + "-1";
    p_->owner = g_bus_own_name_on_connection(p_->conn, name.c_str(),
        G_BUS_NAME_OWNER_FLAGS_NONE, nullptr, nullptr, nullptr, nullptr);
    if (!p_->owner)
        return false;

    GDBusNodeInfo* sni_node = g_dbus_node_info_new_for_xml(kSniXml, &err);
    if (!sni_node) {
        g_warning("mk3-gui: SNI xml: %s", err->message);
        g_clear_error(&err);
        return false;
    }
    GDBusInterfaceInfo* sni_iface = sni_node->interfaces[0];
    static const GDBusInterfaceVTable sni_vtable = {
        sni_method, sni_get_prop, nullptr, {0}
    };
    p_->sni_reg = g_dbus_connection_register_object(p_->conn, "/StatusNotifierItem",
        sni_iface, &sni_vtable, this, nullptr, &err);
    g_dbus_node_info_unref(sni_node);
    if (!p_->sni_reg) {
        g_warning("mk3-gui: register SNI: %s", err ? err->message : "?");
        g_clear_error(&err);
        return false;
    }

    GDBusNodeInfo* menu_node = g_dbus_node_info_new_for_xml(kMenuXml, &err);
    GDBusInterfaceInfo* menu_iface = menu_node->interfaces[0];
    static const GDBusInterfaceVTable menu_vtable = {
        menu_method, menu_get_prop, nullptr, {0}
    };
    p_->menu_reg = g_dbus_connection_register_object(p_->conn, "/MenuBar",
        menu_iface, &menu_vtable, this, nullptr, &err);
    g_dbus_node_info_unref(menu_node);
    if (!p_->menu_reg) {
        g_warning("mk3-gui: register menu: %s", err ? err->message : "?");
        g_clear_error(&err);
        return false;
    }

    // register with the watcher (waybar etc.)
    GVariant* res = g_dbus_connection_call_sync(p_->conn,
        "org.kde.StatusNotifierWatcher", "/StatusNotifierWatcher",
        "org.kde.StatusNotifierWatcher", "RegisterStatusNotifierItem",
        g_variant_new("(s)", name.c_str()), nullptr,
        G_DBUS_CALL_FLAGS_NONE, 5000, nullptr, &err);
    if (!res) {
        g_warning("mk3-gui: StatusNotifierWatcher unavailable: %s", err->message);
        g_clear_error(&err);
        return true;   // icon object still exported; just no watcher
    }
    g_variant_unref(res);
    registered_ = true;
    return true;
}

} // namespace mk3
