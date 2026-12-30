#include "storage.h"

static SemaphoreHandle_t _storageMutex = NULL;

void storageInit() {
  if (_storageMutex == NULL) {
    _storageMutex = xSemaphoreCreateRecursiveMutex();
  }
}

void storageLock() {
  if (_storageMutex == NULL) storageInit();
  if (_storageMutex != NULL) xSemaphoreTakeRecursive(_storageMutex, portMAX_DELAY);
}

void storageUnlock() {
  if (_storageMutex != NULL) xSemaphoreGiveRecursive(_storageMutex);
}

StorageGuard::StorageGuard() {
  storageLock();
}

StorageGuard::~StorageGuard() {
  storageUnlock();
}
