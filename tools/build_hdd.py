"""Build the original limited native-SCSI boot profile on Ubuntu."""
from pathlib import Path
import argparse,subprocess,tempfile,shutil
import mkhds_boot
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--tree',type=Path);a=p.parse_args()
    if a.output.exists() or a.output.is_symlink():raise FileExistsError(a.output)
    output=a.output.resolve()
    if output.exists() or output.is_symlink():raise FileExistsError(output)
    if a.tree and ((ROOT/'build').resolve()==a.tree.resolve() or (ROOT/'build').resolve().is_relative_to(a.tree.resolve())):raise ValueError('input tree includes build workspace')
    subprocess.run(['make','HDD_BOOT=1','parts','build/boot-hdd.bin'],cwd=ROOT,check=True)
    subprocess.run(['make','-C','userland/boot-floppy'],cwd=ROOT,check=True)
    with tempfile.TemporaryDirectory(prefix='hdd-root-',dir=ROOT/'build') as tmp:
        tree=Path(tmp)/'root'
        if a.tree:
            if a.tree.is_symlink() or any(x.is_symlink() for x in a.tree.rglob('*')):raise ValueError('symlink in input tree')
            shutil.copytree(a.tree,tree)
        else:tree.mkdir()
        (tree/'SYS').mkdir(exist_ok=True)
        driver=tree/'SYS/FDD1.X'
        if driver.exists():raise ValueError('SYS/FDD1.X is reserved')
        shutil.copyfile(ROOT/'build/boot-floppy/FDD1.X',driver)
        config=tree/'CONFIG.SYS';previous=config.read_bytes() if config.exists() else b''
        config.write_bytes(b'DEVICE=\\SYS\\FDD1.X\r\n'+previous)
        subprocess.run(['make','HDD_BOOT=1','TREE='+str(tree),'OUTPUT=build/hdd-volume.xdf','image'],cwd=ROOT,check=True)
        mkhds_boot.update(ROOT/'build/boot-hdd.bin',ROOT/'build/hdd-volume.xdf',output)
if __name__=='__main__':main()
