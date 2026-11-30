#include <stdlib.h>
#include <stdio.h>
void wshim_longjmp(void){ fprintf(stderr,"lua longjmp (error) - abort\n"); abort(); }
int setregid(int a,int b){(void)a;(void)b;return 0;}
int setreuid(int a,int b){(void)a;(void)b;return 0;}
int setgid(int a){(void)a;return 0;}
int setuid(int a){(void)a;return 0;}
int getegid(void){return 0;} int getgid(void){return 0;} int geteuid(void){return 0;} int getuid(void){return 0;}
char *getlogin(void){return "player";}
void *getpwnam(const char *n){(void)n;return 0;}
void *getpwuid(int u){(void)u;return 0;}
char *tmpnam(char *s){static char b[32]="/tmp/zbtmp";return s?s:b;}
