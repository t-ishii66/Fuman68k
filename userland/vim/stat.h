/* SPDX-License-Identifier: MIT. Bridge the old libc header name to Newlib. */
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>
#include <errno.h>
#ifndef MAXNAMLEN
#define MAXNAMLEN 255
#endif
