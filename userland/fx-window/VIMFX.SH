# SPDX-License-Identifier: MIT
# Standard Vim3 in A:/BIN; FX default terminal size is 60 by 20.
export LINES=20
export COLUMNS=60
export VIMINIT='source A:\BIN\FXVIM.RC'
export path='A:\BIN;B:\BIN'
vim -d -n -T builtin_x68k $1
