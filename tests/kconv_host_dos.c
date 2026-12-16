/* Original MIT host-only POSIX adapter; fault injection never affects diagnostics. */
#include <x68k/dos.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
static int infd=-1,outfd=-1,pass=1,started;
static unsigned opens,creates,reads,writes,seeks,closes,deletes;
static unsigned long rb[2],wb,stdout_bytes,stderr_bytes;
static long setting(const char *name,long fallback)
{const char *s=getenv(name);return s?strtol(s,0,10):fallback;}
static void trace(void)
{
    const char *p=getenv("KCONV_TEST_TRACE");if(!p)return;
    FILE *f=fopen(p,"w");if(!f)return;
    fprintf(f,"{\"opens\":%u,\"creates\":%u,\"reads\":%u,\"writes\":%u,\"seeks\":%u,\"closes\":%u,\"deletes\":%u,\"read1\":%lu,\"read2\":%lu,\"written\":%lu,\"stdout\":%lu,\"stderr\":%lu}\n",opens,creates,reads,writes,seeks,closes,deletes,rb[0],rb[1],wb,stdout_bytes,stderr_bytes);
    fclose(f);
}
static void init(void){if(!started){started=1;atexit(trace);}}
int _dos_open(const char *p,int mode){init();++opens;if(mode)return -1;infd=open(p,O_RDONLY);return infd;}
int _dos_newfile(const char *p,int attr){init();++creates;if(attr)return -1;outfd=open(p,O_WRONLY|O_CREAT|O_EXCL,0666);return outfd;}
int _dos_read(int fd,void *p,unsigned n)
{
    init();++reads;long chunk=setting("KCONV_TEST_READ_CHUNK",0);
    if(chunk>0&&n>(unsigned long)chunk)n=(unsigned)chunk;
    if(setting("KCONV_TEST_READ_FAIL_PASS",0)==pass){
        long at=setting("KCONV_TEST_READ_FAIL_AT",0);
        if(rb[pass-1]>=(unsigned long)at)return -1;
        if(n>(unsigned long)at-rb[pass-1])n=(unsigned)((unsigned long)at-rb[pass-1]);
    }
    ssize_t r=read(fd,p,n);if(r>0)rb[pass-1]+=(unsigned long)r;return (int)r;
}
int _dos_write(int fd,const void *p,unsigned n)
{
    init();if(fd==outfd){
        ++writes;if(setting("KCONV_TEST_WRITE_ZERO",0))return 0;
        long at=setting("KCONV_TEST_WRITE_FAIL_AT",-1);
        if(at>=0){if(wb>=(unsigned long)at)return -1;if(n>(unsigned long)at-wb)n=(unsigned)((unsigned long)at-wb);}
        long chunk=setting("KCONV_TEST_WRITE_CHUNK",0);if(chunk>0&&n>(unsigned long)chunk)n=(unsigned)chunk;
    }
    ssize_t r=write(fd,p,n);if(r>0){if(fd==outfd)wb+=(unsigned long)r;else if(fd==1)stdout_bytes+=(unsigned long)r;else if(fd==2)stderr_bytes+=(unsigned long)r;}return (int)r;
}
int32_t _dos_seek(int fd,int32_t offset,int mode)
{init();++seeks;if(setting("KCONV_TEST_SEEK_FAIL",0)||setting("KCONV_TEST_SEEK_FAIL_CALL",0)==(long)seeks)return -1;off_t r=lseek(fd,offset,mode);if(r==0&&rb[0])pass=2;return (int32_t)r;}
int _dos_close(int fd)
{init();++closes;const char *s=getenv("KCONV_TEST_CLOSE_FAIL");int fail=s&&((fd==infd&&!strcmp(s,"input"))||(fd==outfd&&!strcmp(s,"output")));int r=close(fd);return fail?-1:r;}
int _dos_delete(const char *p){init();++deletes;if(setting("KCONV_TEST_DELETE_FAIL",0)){errno=EACCES;return -1;}return unlink(p);}
int _dos_print(const char *p){return _dos_write(1,p,(unsigned)strlen(p));}
