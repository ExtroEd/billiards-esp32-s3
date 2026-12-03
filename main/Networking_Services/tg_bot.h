#ifndef TG_BOT_H
#define TG_BOT_H

#include "esp_err.h"
#include "secrets.h"

void tg_bot_send_status_report(const char *target_chat_id);

void tg_bot_send_text(const char *target_chat_id, const char *text);

#endif // TG_BOT_H
