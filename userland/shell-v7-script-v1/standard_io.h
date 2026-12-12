/* Original shell-owned references. Child CLOSE/DUP2 must not lose the shell's
 * bindings. Duplicates share the stream position: this does not rewind input. */
#ifndef FUMAN_SHELL_STANDARD_IO_H
#define FUMAN_SHELL_STANDARD_IO_H
struct fsh_standard_io { int handles[5]; };
static int fsh_standard_save(struct fsh_standard_io *saved,
    int (*duplicate)(int),int (*close_handle)(int))
{
    int i,j,result;
    for(i=0;i<5;++i) saved->handles[i]=-1;
    for(i=0;i<5;++i) {
        result=duplicate(i);
        if(result<0) {
            for(j=0;j<i;++j) {
                close_handle(saved->handles[j]);saved->handles[j]=-1;
            }
            return result;
        }
        saved->handles[i]=result;
    }
    return 0;
}
static int fsh_standard_restore(struct fsh_standard_io *saved,
    int (*duplicate_to)(int,int),int (*close_handle)(int))
{
    int i,result,error=0;
    for(i=0;i<5;++i) {
        result=duplicate_to(saved->handles[i],i);
        if(result<0 && !error) error=result;
    }
    /* Attempt all restorations before releasing any backup reference. */
    for(i=0;i<5;++i) {
        result=close_handle(saved->handles[i]);saved->handles[i]=-1;
        if(result<0 && !error) error=result;
    }
    return error;
}
#endif
