#include "HelloPlugin.h"

void HelloPlugin::on_setup() {
  Serial.println("[HelloPlugin] setup");
}

void HelloPlugin::on_start_play() {
  Serial.println("[HelloPlugin] play");
}

void HelloPlugin::on_stop_play() {
  Serial.println("[HelloPlugin] stop");
}

void HelloPlugin::on_ticker() {
  // Called once per second.
}

YORADIO_REGISTER_PLUGIN(HelloPlugin);
