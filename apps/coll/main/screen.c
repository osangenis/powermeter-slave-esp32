#include "ui_common.h"
#include "screen.h"

void screen_init(void)
{
    ui_gauge_create();
    ui_gauge_show_status("Waiting for\nthe meter");
}

void screen_show_reading(const power_reading_t *reading)
{
    ui_gauge_show_reading(reading);
}
