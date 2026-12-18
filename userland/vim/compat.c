/* SPDX-License-Identifier: MIT.
 * The old libc extension is absent in Newlib. Leave Rows/Columns unchanged so
 * the original port selects LINES/COLUMNS, then the public IOCS fallback. */
int getlinecol(void) { return 0; }
