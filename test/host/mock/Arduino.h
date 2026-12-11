// Minimal host mock of the Arduino core (for syntax/logic checking only)
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <string>
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define F(x) x
typedef bool boolean;
typedef uint8_t byte;
#define PROGMEM
#define pgm_read_byte(a) (*(a))
#define pgm_read_word(a) (*(a))
#define pgm_read_dword(a) (*(a))
#define PSTR(x) x
inline void delay(unsigned long){}
inline void delayMicroseconds(unsigned int){}
inline void yield(){}
inline unsigned long micros(){return 0;}
#define noInterrupts()
#define interrupts()
uint32_t millis();
void pinMode(uint8_t,uint8_t);
int digitalRead(uint8_t);
void digitalWrite(uint8_t,uint8_t);
void tone(uint8_t,unsigned int);
void noTone(uint8_t);
class Print {
 public:
  virtual size_t write(uint8_t c){ putchar(c); return 1; }
  virtual size_t write(const uint8_t*b,size_t n){ for(size_t i=0;i<n;i++) write(b[i]); return n; }
  size_t write(const char*s){ return write((const uint8_t*)s,strlen(s)); }
  size_t print(const char*s){ return write(s); }
  size_t print(char c){ return write((uint8_t)c); }
  size_t print(int v){ char b[16]; snprintf(b,16,"%d",v); return write(b);} 
  size_t println(const char*s){ write(s); return write("\n"); }
  size_t println(){ return write("\n"); }
  size_t print(unsigned long v,int=10){ char b[24]; snprintf(b,24,"%lu",v); return write(b);} 
  size_t print(long v,int=10){ char b[24]; snprintf(b,24,"%ld",v); return write(b);} 
  size_t print(unsigned int v,int=10){ return print((unsigned long)v);} 
  size_t print(unsigned char v,int=10){ return print((unsigned long)v);} 
  size_t print(double v,int=2){ char b[32]; snprintf(b,32,"%f",v); return write(b);} 
  size_t printf(const char*f,...) __attribute__((format(printf,2,3)));
};
inline size_t Print::printf(const char*f,...){ va_list a; va_start(a,f); size_t n=vprintf(f,a); va_end(a); return n; }
class HardwareSerial : public Print { public: void begin(unsigned long){} };
extern HardwareSerial Serial;
