#ifndef YORADIO_DIAGNOSTICS_H
#define YORADIO_DIAGNOSTICS_H

#include <Arduino.h>

void diagRegisterTask(const char* name, TaskHandle_t handle = NULL);
void diagLogStacks();

#endif
