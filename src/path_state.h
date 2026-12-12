/* Original logical CURDIR / physical lookup pairing after directory rename. */
#ifndef FUMAN_PATH_STATE_H
#define FUMAN_PATH_STATE_H
#include "path_core.h"
static int path_change_pair(const struct file_volume *v, char *logical, char *physical,
    const char *input, unsigned drive)
{
    char next_logical[PATH_INPUT_BYTES], next_physical[PATH_INPUT_BYTES];
    unsigned i;
    int status = path_resolve(v, physical, input, drive, next_physical, 1);
    if (status) return status;
    status = path_resolve(v, logical, input, drive, next_logical, 2);
    if (status) return status;
    for (i = 0; next_logical[i]; ++i)
        if (i >= 60) return -13;
    for (i = 0; next_physical[i]; ++i)
        if (i >= 60) return -13;
    for (i = 0; (logical[i] = next_logical[i]) != 0; ++i) {}
    for (i = 0; (physical[i] = next_physical[i]) != 0; ++i) {}
    return 0;
}
static int path_rename_current_limit(const char *current, const char *old_path,
    const char *new_path, char *output,unsigned capacity)
{
    unsigned i, j = 0, trail_a = 0, trail_b = 0;
    for (i = 0; old_path[i] && current[i]; ++i) {
        unsigned char a = old_path[i], b = current[i];
        if (!trail_a && a >= 'a' && a <= 'z') a -= 32;
        if (!trail_b && b >= 'a' && b <= 'z') b -= 32;
        if (a != b) break;
        trail_a = !trail_a && human_name_lead((unsigned char)old_path[i]);
        trail_b = !trail_b && human_name_lead((unsigned char)current[i]);
    }
    if (!old_path[i] && (!current[i] || current[i] == '\\')) {
        while (new_path[j]) {
            if (j >= capacity - 1) return -13;
            output[j] = new_path[j]; ++j;
        }
        current += i;
    }
    for (i = 0; current[i]; ++i) {
        if (j >= capacity - 1) return -13;
        output[j++] = current[i];
    }
    output[j] = 0;
    return 0;
}
static int path_rename_current(const char *current,const char *old_path,
    const char *new_path,char output[PATH_CURRENT_BYTES])
{ return path_rename_current_limit(current,old_path,new_path,output,PATH_CURRENT_BYTES); }
#endif
