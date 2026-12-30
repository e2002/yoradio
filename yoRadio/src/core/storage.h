#ifndef YORADIO_STORAGE_H
#define YORADIO_STORAGE_H

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

void storageInit();
void storageLock();
void storageUnlock();

class StorageGuard {
  public:
    StorageGuard();
    ~StorageGuard();
  private:
    StorageGuard(const StorageGuard&);
    StorageGuard& operator=(const StorageGuard&);
};

#endif
