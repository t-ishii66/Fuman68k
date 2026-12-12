/* Original RTC-to-FAT conversion from the documented IOCS public formats. */
#ifndef FUMAN_CLOCK_H
#define FUMAN_CLOCK_H
unsigned clock_date_bcd(void);
unsigned clock_time_bcd(void);
void clock_set_time_binary(unsigned time);
int clock_set_date_binary(unsigned date);
int clock_decode_date(unsigned bcd, unsigned *date, unsigned *weekday);
int clock_decode_time(unsigned bcd, unsigned *time);
int clock_now(unsigned *stamp);
int dos_getdate(void);
int dos_gettime(void);
int dos_gettim2(void);
int dos_settim2(unsigned time);
int dos_settime(unsigned time);
int dos_setdate(unsigned date);
#endif
