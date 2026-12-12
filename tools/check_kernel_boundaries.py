"""Check linked own-kernel BSS before any target boot; no guest inspection."""
from pathlib import Path
import argparse
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('symbols', type=Path)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
constants = {name: int(value, 16) for name, value in re.findall(
    r'^#define (FUMAN_\w+) (0x[0-9a-fA-F]+)UL$', (root/'src/layout.h').read_text(), re.M)}
symbols = {}
for line in args.symbols.read_text().splitlines():
    fields = line.split()
    if len(fields) == 3 and re.fullmatch('[0-9a-fA-F]+', fields[0]):
        symbols[fields[2]] = int(fields[0], 16)
assert symbols['_start'] == constants['FUMAN_KERNEL_BASE']
assert constants['FUMAN_KERNEL_BASE'] < symbols['_end'] <= constants['FUMAN_ROOT_BASE'], (
    'kernel BSS overlaps root buffer', hex(symbols['_end']), hex(constants['FUMAN_ROOT_BASE']))
print('PASS own kernel end=%06X root=%06X headroom=%d' % (
    symbols['_end'], constants['FUMAN_ROOT_BASE'], constants['FUMAN_ROOT_BASE']-symbols['_end']))
