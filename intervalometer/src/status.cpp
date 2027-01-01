#include "status.h"
#include "platform.h"

int statusCode = 0;
char statusMsg[256] = BOARD_NAME " booted.";

void setStatus(int code, const char* format, ...) {
  statusCode = code;
  va_list args;
  va_start(args, format);
  vsnprintf(statusMsg, sizeof(statusMsg), format, args);
  va_end(args);
}
