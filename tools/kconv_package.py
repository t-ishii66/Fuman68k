"""Package the original KCONV command and all redistribution notices, MIT."""
from pathlib import Path
import hashlib
import json
import shutil
import tempfile
import time

ROOT=Path(__file__).resolve().parents[1]

def package():
    binary=ROOT/'build/KCONV.X'
    if binary.read_bytes()[:2]!=b'HU':raise ValueError('build KCONV.X with the Human-target SDK first')
    files={'BIN/KCONV.X':binary.read_bytes(),
           'LICENSES/UNICODE.TXT':(ROOT/'LICENSES/Unicode-3.txt').read_bytes(),
           'LICENSES/FUMAN.TXT':(ROOT/'LICENSE').read_bytes()}
    for long,short in [('COPYING.NEWLIB-4.5.0.20241231.txt','NEWLIB.TXT'),
                       ('elf2x68k-src-LICENSE.txt','SDK-BSD.TXT'),
                       ('GCC-13.4.0-COPYING3.txt','GCC-GPL.TXT'),
                       ('GCC-13.4.0-COPYING.RUNTIME.txt','GCC-RT.TXT')]:
        files['LICENSES/'+short]=(ROOT/'LICENSES'/long).read_bytes()
    files['KCONV.TXT']=(
        'KCONV -f sjis|euc|utf8 -t sjis|euc|utf8 INPUT OUTPUT\r\n'
        'OUTPUT must not exist. Input is validated before output creation.\r\n'
        'Invalid or unrepresentable characters are errors, never replaced silently.\r\n'
        'Line endings and half-width kana are preserved; UTF-8 BOM is removed.\r\n'
        'Shift-JIS is JIS0201/0208, EUC-JP also includes JIS0212. No CP932/JIS0213.\r\n'
        'Original program: Fuman68k contributors, MIT.\r\n'
        'Mapping data: Unicode, Inc., Unicode License V3; see LICENSES/UNICODE.TXT.\r\n'
        'Modified mapping JIS0208 2140 uses U+FF3C to match modern strict codecs.\r\n'
        'Data: https://www.unicode.org/Public/MAPPINGS/OBSOLETE/EASTASIA/JIS/\r\n'
        'SDK/runtime conditions remain in LICENSES. Retain notices on redistribution.\r\n').encode('ascii')
    files['KCINFO.TXT']=(json.dumps(dict(
        files={name:hashlib.sha256(data).hexdigest() for name,data in sorted(files.items())},
        sources={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest()
                 for p in sorted((ROOT/'userland/kconv').glob('*')) if p.is_file()}),indent=2)+'\n').encode()
    output=ROOT/'build/kconv/package'
    if output.is_dir() and not output.is_symlink():
        existing={str(p.relative_to(output)):p.read_bytes() for p in output.rglob('*') if p.is_file() and not p.is_symlink()}
        expected_dirs={str(Path(name).parent) for name in files if str(Path(name).parent)!='.'}
        dirs={str(p.relative_to(output)) for p in output.rglob('*') if p.is_dir()}
        if existing==files and dirs==expected_dirs and not any(p.is_symlink() for p in output.rglob('*')):return
    output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as directory:
        stage=Path(directory)/'package';stage.mkdir()
        for name,data in files.items():
            target=stage/name;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
        if output.exists():
            history=output.parent/'previous';history.mkdir(exist_ok=True)
            output.rename(history/str(time.time_ns()))
        stage.rename(output)
    print('Packaged KCONV:',output)

if __name__=='__main__':package()
