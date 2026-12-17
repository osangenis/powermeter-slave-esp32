idf_component_register(SRCS "ui_common.c" "ui_gauge.c" "fonts/ui_font_digits_84.c"
                       INCLUDE_DIRS "include"
                       REQUIRES board power_link
                       PRIV_REQUIRES app_config thermal_guard)
