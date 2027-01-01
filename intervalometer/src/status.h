#ifndef ESP_INT_STATUS_H
#define ESP_INT_STATUS_H

extern int statusCode;
extern char statusMsg[256];

// Sets the message with the same format as printf()
extern void setStatus(int code, const char* format, ...)
    __attribute__((format(printf, 2, 3)));

#endif
