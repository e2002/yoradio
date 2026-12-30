#include "diagnostics.h"

#define DIAG_MAX_TASKS 10
static TaskHandle_t _diagHandles[DIAG_MAX_TASKS];
static const char* _diagNames[DIAG_MAX_TASKS];
static uint8_t _diagCount = 0;

void diagRegisterTask(const char* name, TaskHandle_t handle) {
  if(handle == NULL) handle = xTaskGetCurrentTaskHandle();
  if(handle == NULL || name == NULL) return;
  for(uint8_t i = 0; i < _diagCount; i++) {
    if(_diagHandles[i] == handle) {
      _diagNames[i] = name;
      return;
    }
  }
  if(_diagCount >= DIAG_MAX_TASKS) return;
  _diagHandles[_diagCount] = handle;
  _diagNames[_diagCount] = name;
  _diagCount++;
}

void diagLogStacks() {
  Serial.printf("##[STACK]# free stack bytes:");
  for(uint8_t i = 0; i < _diagCount; i++) {
    if(_diagHandles[i] == NULL) continue;
    UBaseType_t high = uxTaskGetStackHighWaterMark(_diagHandles[i]);
    Serial.printf(" %s=%u", _diagNames[i], (unsigned)high);
  }
  Serial.println();
}
