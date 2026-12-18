# SPDX-License-Identifier: MIT
# External Vim3 in B:/BIN; FX default terminal size is 60 by 20.
export LINES=20
export COLUMNS=60
export VIMINIT='source A:\BIN\FXVIM.RC'
export path='B:\BIN;A:\BIN'
vim -d -n -T builtin_x68k $1
