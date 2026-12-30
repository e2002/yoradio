#include "pluginsManager.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace {
struct PluginRegistry {
  Plugin* items[MAX_PLUGINS];
  size_t count;
  PluginRegistry() : items(), count(0) {}
};
PluginRegistry& registry() {
  static PluginRegistry instance;
  return instance;
}
SemaphoreHandle_t callbackMutex() {
  static SemaphoreHandle_t mutex = NULL;
  if (mutex == NULL) {
    mutex = xSemaphoreCreateRecursiveMutex();
  }
  return mutex;
}
} // namespace

// Stateless global gateway: safe to call during global constructors.
pluginsManager pm;

Plugin::Plugin() {
  registerPlugin();
}

Plugin::~Plugin() {
  unregisterPlugin();
}

void Plugin::registerPlugin() {
  pm.add(this);
}

void Plugin::unregisterPlugin() {
  pm.remove(this);
}

void pluginsManager::add(Plugin* plugin) {
  if (plugin == NULL) return;
  PluginRegistry& reg = registry();
  for (size_t i = 0; i < reg.count; i++) {
    if (reg.items[i] == plugin) return;
  }
  if (reg.count >= MAX_PLUGINS) return;
  reg.items[reg.count++] = plugin;
}

void pluginsManager::remove(Plugin* plugin) {
  if (plugin == NULL) return;
  PluginRegistry& reg = registry();
  for (size_t i = 0; i < reg.count; i++) {
    if (reg.items[i] == plugin) {
      for (size_t j = i + 1; j < reg.count; j++) {
        reg.items[j - 1] = reg.items[j];
      }
      reg.count--;
      reg.items[reg.count] = NULL;
      return;
    }
  }
}

size_t pluginsManager::count() const {
  return registry().count;
}

Plugin* pluginsManager::get(size_t index) const {
  PluginRegistry& reg = registry();
  if (index < reg.count) return reg.items[index];
  return NULL;
}

void pluginsManager::lock() const {
  SemaphoreHandle_t mutex = callbackMutex();
  if (mutex != NULL) xSemaphoreTakeRecursive(mutex, portMAX_DELAY);
}

void pluginsManager::unlock() const {
  SemaphoreHandle_t mutex = callbackMutex();
  if (mutex != NULL) xSemaphoreGiveRecursive(mutex);
}
