/* Own bounded DEVICE parser, preserving source and public INIT token list. */
#ifndef FUMAN_CONFIG_DEVICES_H
#define FUMAN_CONFIG_DEVICES_H
#define CONFIG_DEVICE_PATH_BYTES 256U
#define CONFIG_DEVICE_LINE_BYTES 512U
struct config_device_line {
    char path[CONFIG_DEVICE_PATH_BYTES];
    char raw[CONFIG_DEVICE_LINE_BYTES];
    unsigned char args[CONFIG_DEVICE_LINE_BYTES];
    unsigned args_bytes,argc;
};
/* 1 DEVICE, 0 other/comment, -13 malformed, -8 bounded output overflow.
 * Quotes are removed for path/tokens, whitespace outside quotes separates
 * tokens; SJIS pairs are opaque. raw keeps the value (without CR/LF).
 * INIT args include the filename, each token NUL and a final extra NUL.
 * Quoted-token acceptance is this bounded profile, pending Human comparison. */
int config_devices_parse(const unsigned char *line,unsigned bytes,struct config_device_line *out);
#endif
