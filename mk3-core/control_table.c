/* control_table.c - expands the shared control list into the table array. */
#include "mk3_core.h"

#ifndef __cplusplus
const struct mk3_control mk3_controls[MK3_CONTROL_COUNT] = {
    MK3_CONTROL_TABLE(MK3_ROW_INIT)
};
#endif

int mk3_control_index(const char *name)
{
    for (int i = 0; i < MK3_CONTROL_COUNT; i++)
        if (mk3_streq(mk3_controls[i].name, name))
            return i;
    return -1;
}

int mk3_control_index_of(uint8_t kind, uint8_t aux)
{
    for (int i = 0; i < MK3_CONTROL_COUNT; i++)
        if (mk3_controls[i].kind == kind && mk3_controls[i].aux == aux)
            return i;
    return -1;
}
