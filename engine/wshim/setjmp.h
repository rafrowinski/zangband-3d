#ifndef WSHIM_SETJMP_H
#define WSHIM_SETJMP_H
typedef int jmp_buf[1];
void wshim_longjmp(void);
#define setjmp(b) 0
#define longjmp(b,v) wshim_longjmp()
#endif
