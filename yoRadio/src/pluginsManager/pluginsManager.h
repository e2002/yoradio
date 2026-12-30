#ifndef PLUGINSMANAGER_H
#define PLUGINSMANAGER_H

#include <Arduino.h>
#include <utility>
#include "../core/common.h"

#ifndef MAX_PLUGINS
  #define MAX_PLUGINS 16
#endif

class pluginsManager;

/**
 * Base class for yoRadio plugins.
 *
 * A plugin is a global singleton object. Derive from Plugin, override the
 * hooks you need, and define exactly one instance in a .cpp file under
 * src/plugins/<MyPlugin>/ (Arduino compiles all .cpp files under src/).
 *
 * Plugin() automatically registers the instance; no manual registerPlugin()
 * call is required. Registration is safe during global constructors.
 *
 * Example:
 *   // src/plugins/MyPlugin/MyPlugin.h
 *   #pragma once
 *   #include "../../pluginsManager/pluginsManager.h"
 *   class MyPlugin : public Plugin {
 *    public:
 *     void on_setup() override;
 *   };
 *
 *   // src/plugins/MyPlugin/MyPlugin.cpp
 *   #include "MyPlugin.h"
 *   void MyPlugin::on_setup() { Serial.println("MyPlugin"); }
 *   YORADIO_REGISTER_PLUGIN(MyPlugin);
 */
class Plugin {
public:
  Plugin();
  virtual ~Plugin();

  /** Called at the beginning of setup(), before config/display/player init. */
  virtual void on_setup() {}

  /** Called at the end of setup(). */
  virtual void on_end_setup() {}

  /** Called after a successful network connection. */
  virtual void on_connect() {}

  /** Called when playback starts. */
  virtual void on_start_play() {}

  /** Called when playback stops. */
  virtual void on_stop_play() {}

  /** Called when the current track title changes. */
  virtual void on_track_change() {}

  /** Called when the current station changes. */
  virtual void on_station_change() {}

  /**
   * Called when a display queue item is dequeued (DspTask/core 0).
   * Set result=false to skip the default display handling of this item.
   */
  virtual void on_display_queue(requestParams_t &request, bool &result) { (void)request; (void)result; }

  /** Called when the player UI becomes visible. */
  virtual void on_display_player() {}

  /** Called once per second (main loop/core 1). */
  virtual void on_ticker() {}

  /** Called when a button/encoder click is handled. */
  virtual void on_btn_click(controlEvt_e &btnid) { (void)btnid; }

protected:
  void registerPlugin();
  void unregisterPlugin();
};

class pluginsManager {
public:
  void add(Plugin* plugin);
  void remove(Plugin* plugin);
  size_t count() const;
  Plugin* get(size_t index) const;

  // Serializes plugin callback execution (recursive).
  void lock() const;
  void unlock() const;

  template <typename Func, typename... Args>
  inline void call_event(Func&& func, Args&&... args){
    lock();
    for (size_t i = 0; i < count(); i++) {
      Plugin* plugin = get(i);
      if (plugin) {
        (plugin->*func)(std::forward<Args>(args)...);
      }
    }
    unlock();
  }

  inline void on_setup(){ call_event(&Plugin::on_setup); }
  inline void on_end_setup(){ call_event(&Plugin::on_end_setup); }
  inline void on_connect(){ call_event(&Plugin::on_connect); }
  inline void on_start_play(){ call_event(&Plugin::on_start_play); }
  inline void on_stop_play(){ call_event(&Plugin::on_stop_play); }
  inline void on_track_change(){ call_event(&Plugin::on_track_change); }
  inline void on_station_change(){ call_event(&Plugin::on_station_change); }
  inline void on_display_queue(requestParams_t &request, bool& result){ call_event(&Plugin::on_display_queue, request, result); }
  inline void on_display_player(){ call_event(&Plugin::on_display_player); }
  inline void on_ticker(){ call_event(&Plugin::on_ticker); }
  inline void on_btn_click(controlEvt_e &btnid){ call_event(&Plugin::on_btn_click, btnid); }
};

// Create one global plugin instance in the plugin's .cpp file.
#define YORADIO_REGISTER_PLUGIN(ClassName) static ClassName _yoradio_plugin_##ClassName

extern pluginsManager pm;

#endif // PLUGINSMANAGER_H
