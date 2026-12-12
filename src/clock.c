#include "clock.h"
static int decimal_byte(unsigned value)
{
    if ((value & 15) > 9 || (value >> 4) > 9) return -1;
    return (int)((value >> 4) * 10 + (value & 15));
}
int clock_decode_date(unsigned bcd, unsigned *date, unsigned *weekday)
{
    static const unsigned char days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    int year = decimal_byte((bcd >> 16) & 255);
    int month = decimal_byte((bcd >> 8) & 255);
    int day = decimal_byte(bcd & 255);
    unsigned limit, week = bcd >> 24;
    if (year < 0 || month < 1 || month > 12 || day < 1 || week > 6) return -1;
    year += 1980; /* IOCS year BCD counts from 1980; public RTC probe confirms 46 -> 2026. */
    limit = days[month - 1];
    /* 1980..2079 contains only century 2000, which is a leap year. */
    if (month == 2 && !(year & 3)) ++limit;
    if ((unsigned)day > limit) return -1;
    *date = ((unsigned)(year - 1980) << 9) | ((unsigned)month << 5) | (unsigned)day;
    *weekday = week;
    return 0;
}
int clock_decode_time(unsigned bcd, unsigned *time)
{
    int hour = decimal_byte((bcd >> 16) & 255);
    int minute = decimal_byte((bcd >> 8) & 255);
    int second = decimal_byte(bcd & 255);
    if ((bcd >> 24) || hour < 0 || hour > 23 || minute < 0 || minute > 59 ||
        second < 0 || second > 59) return -1;
    *time = ((unsigned)hour << 11) | ((unsigned)minute << 5) | ((unsigned)second >> 1);
    return 0;
}
/* MPX68K's public TIMEGET can set bit24 while public TIMEBIN returns the
 * ordinary lower-three-byte time. Tolerate that observed bit at the IOCS
 * boundary; retain strict validation for the generic BCD decoder and all
 * other upper bits. This does not assume an undocumented 12/24-hour mode. */
static int clock_decode_iocs_time(unsigned bcd, unsigned *time)
{
    return clock_decode_time(bcd & 0xfeffffffU, time);
}
int clock_now(unsigned *stamp)
{
    unsigned attempt;
    for (attempt = 0; attempt < 4; ++attempt) {
        unsigned first = clock_date_bcd(), time = clock_time_bcd();
        unsigned last = clock_date_bcd(), date, weekday, packed_time;
        if (first != last) continue;
        /* FAT timestamps contain no weekday. Some RTCs return weekday 7
         * outside public DATEGET 0..6; validate only the calendar here.
         * Keep the generic decoder and DOS GETDATE weekday contract strict. */
        if (clock_decode_date(first & 0x00ffffffU, &date, &weekday) ||
            clock_decode_iocs_time(time, &packed_time)) return -1;
        *stamp = (date << 16) | packed_time;
        return 0;
    }
    return -1;
}
int dos_getdate(void)
{
    unsigned raw=clock_date_bcd(),date,weekday;
    if ((raw>>24)==7) {
        static const unsigned char days[]={31,28,31,30,31,30,31,31,30,31,30,31};
        unsigned year,month,day,i;
        /* Tested RTC input has W=7 on Saturday, outside DATEGET's 0..6.
         * Preserve every valid public weekday; recover only this invalid
         * value from an otherwise valid calendar. Never write the RTC. */
        if(clock_decode_date(raw&0x00ffffffU,&date,&weekday)) return -1;
        year=date>>9;month=(date>>5)&15;day=date&31;
        weekday=2; /* 1980-01-01 was Tuesday. Range ends before 2100. */
        for(i=0;i<year;++i) {
            weekday+=1+(!(i&3));
            if(weekday>=7)weekday-=7;
        }
        for(i=0;i+1<month;++i) {
            weekday+=days[i]+(i==1 && !(year&3));
            while(weekday>=7)weekday-=7;
        }
        weekday+=day-1;
        while(weekday>=7)weekday-=7;
    } else if (clock_decode_date(raw, &date, &weekday)) return -1;
    return (int)((weekday << 16) | date);
}
int dos_gettime(void)
{
    unsigned time;
    return clock_decode_iocs_time(clock_time_bcd(), &time) ? -1 : (int)time;
}
int dos_gettim2(void)
{
    unsigned raw=clock_time_bcd(), checked;
    if (clock_decode_iocs_time(raw,&checked)) return -1;
    return (decimal_byte((raw>>16)&255)<<16) |
        (decimal_byte((raw>>8)&255)<<8) | decimal_byte(raw&255);
}
int dos_settim2(unsigned time)
{
    /* Public SETTIM2 ignores the upper byte; reject before touching RTC. */
    time &= 0x00ffffffU;
    if ((time >> 16) > 23 || ((time >> 8) & 255) > 59 ||
        (time & 255) > 59) return -1;
    clock_set_time_binary(time);
    return 0;
}
int dos_settime(unsigned time)
{
    return dos_settim2((((time >> 11) & 31) << 16) |
        (((time >> 5) & 63) << 8) | ((time & 31) << 1));
}
static unsigned encode_decimal_byte(unsigned value)
{
    unsigned tens=0;
    while (value>=10) { value-=10; tens+=16; }
    return tens|value;
}
int dos_setdate(unsigned date)
{
    unsigned year=(date>>9)&127, month=(date>>5)&15, day=date&31;
    unsigned checked, weekday, bcd;
    if (year>99) return -1;
    bcd=(encode_decimal_byte(year)<<16) |
        (encode_decimal_byte(month)<<8) | encode_decimal_byte(day);
    if (clock_decode_date(bcd,&checked,&weekday)) return -1;
    return clock_set_date_binary(((year+1980)<<16)|(month<<8)|day);
}
