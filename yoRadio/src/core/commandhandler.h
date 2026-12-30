#ifndef commandhandler_h
#define commandhandler_h

#include <Arduino.h>

class CommandHandler {
public:
  void init();
  void loop();
  bool post(const char *command, const char *value, uint8_t cid=0);
  bool exec(const char *command, const char *value, uint8_t cid=0);

private:
  struct cmdRequest_t {
    char command[65];
    char value[65];
    uint8_t cid;
  };
  QueueHandle_t _queue = nullptr;

  static bool strEquals(const char *a, const char *b) {
    return strcmp(a, b) == 0;
  }
};

extern CommandHandler cmd;

#endif
