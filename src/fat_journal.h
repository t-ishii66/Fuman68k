/* Original one-sector FAT update marker, not a Human68k private structure.
 * 0..7 FUMANJ01; 8 state(0 clean/1 dirty); 9 inverse; 10 version1;
 * 11 zero; 12..15 generation LE; 16..17 CRC16 LE; 18..19 inverse CRC.
 * CRC: first16 bytes, seed FFFF, polynomial1021, MSB first. Rest reserved.
 */
#ifndef FUMAN_FAT_JOURNAL_H
#define FUMAN_FAT_JOURNAL_H
#define FAT_JOURNAL_BYTES 1024
#define FAT_JOURNAL_CLEAN 0
#define FAT_JOURNAL_DIRTY 1
#define FAT_JOURNAL_INVALID -1
typedef char fat_journal_requires_u32[(sizeof(unsigned) == 4) ? 1 : -1];
void fat_journal_format(unsigned char *sector);
int fat_journal_decode(const unsigned char *sector, unsigned *generation);
int fat_journal_set(unsigned char *sector, unsigned state, unsigned generation);
#endif
