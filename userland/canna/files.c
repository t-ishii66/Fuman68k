/* Original Fuman68k Canna file adapter, MIT.
 * Translate only at the DOS boundary; Canna retains Unix-style internal paths.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static int path_copy(char out[260],const char *src)
{
    size_t n;
    if(!src){errno=EINVAL;return -1;}
    for(n=0;src[n];++n){
        if(n>=259){errno=ENAMETOOLONG;return -1;}
        out[n]=src[n]=='/'?'\\':src[n];
    }
    out[n]=0;return 0;
}
int fcan_open(const char *name,int flags,...)
{
    char path[260];int mode=0;
    if(path_copy(path,name))return -1;
    if(flags&O_CREAT){va_list ap;va_start(ap,flags);mode=va_arg(ap,int);va_end(ap);}
#ifdef O_BINARY
    flags|=O_BINARY;
#endif
    return open(path,flags,mode);
}
int fcan_creat(const char *name,mode_t mode)
{return fcan_open(name,O_WRONLY|O_CREAT|O_TRUNC,mode);}
FILE *fcan_fopen(const char *name,const char *mode)
{
    char path[260];
    if(path_copy(path,name))return NULL;
    return fopen(path,mode);
}
int fcan_stat(const char *name,struct stat *st)
{char path[260];return path_copy(path,name)?-1:stat(path,st);}
int fcan_mkdir(const char *name,mode_t mode)
{char path[260];return path_copy(path,name)?-1:mkdir(path,mode);}
int fcan_chmod(const char *name,mode_t mode)
{char path[260];return path_copy(path,name)?-1:chmod(path,mode);}
int fcan_unlink(const char *name)
{char path[260];return path_copy(path,name)?-1:unlink(path);}
int fcan_rename(const char *from,const char *to)
{char a[260],b[260];return path_copy(a,from)||path_copy(b,to)?-1:rename(a,b);}
