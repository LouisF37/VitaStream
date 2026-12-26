/**
 * @file ui_settings_actions.c
 * @brief Config changes shared by the screens
 */

#include "ui/ui_settings_actions.h"

#include "context.h"

void ui_settings_persist_config(void) {
  config_serialize_async(&context.config);
}
