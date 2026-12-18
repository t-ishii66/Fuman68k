/* Original Fuman68k console input service, MIT. */
#ifndef FCAN_SERVICE_H
#define FCAN_SERVICE_H
#include <stdlib.h>
/* The optional dictionary disk is B; an explicit environment override wins. */
static inline char *fcan_dictionary_home(void)
{
 char *home=getenv("CANNA_HOME");
 return home&&*home?home:"B:\\SHARE\\IME";
}
/* -1: not a service command; otherwise command exit status. */
int fcan_service_command(int argc,char **argv);
#endif
