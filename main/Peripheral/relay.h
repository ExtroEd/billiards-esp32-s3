#ifndef RELAY_H
#define RELAY_H

#include <stdbool.h>

/**
 * @brief Инициализация пина реле света
 */
void relay_init(void);

/**
 * @brief Включить или выключить реле
 * @param enable true — включить (свет горит), false — выключить
 */
void relay_set_state(bool enable);

/**
 * @brief Получить текущее аппаратное состояние реле
 */
bool relay_get_state(void);

#endif // RELAY_H
