"""Build Canna's standard dictionaries using Ubuntu host tools (not the SDK).
Original Fuman68k build adapter, MIT. Upstream sources retain their licenses.
"""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile


def build_dictionaries(source, output, cc='cc'):
    if output.exists():
        raise ValueError('Dictionary output exists; preserve it before rebuilding')
    with tempfile.TemporaryDirectory(dir=output.parent) as work:
        out=Path(work)
        inc=out/'include'
        for folder in (inc/'canna',inc/'RKindep',out/'obj',out/'bin',out/'logs',out/'grammar',out/'words'):
            folder.mkdir(parents=True)
        shutil.copyfile(source/'lib/RK/RK.h',inc/'canna/RK.h')
        for name in ('sysdep.h','jrkanji.h','keydef.h','mfdef.h'):
            shutil.copyfile(source/'canna'/name,inc/'canna'/name)
        for name in ('ccompat.h','patchlevel.h','net.h'):
            shutil.copyfile(source/'canna'/name,inc/name)
        for name in ('cfuncs.h','ecfuncs.h','cksum.h','file.h','strops.h'):
            shutil.copyfile(source/'lib/RKindep'/name,inc/'RKindep'/name)
        features=('STDC_HEADERS HAVE_STDLIB_H HAVE_STRING_H HAVE_STRINGS_H HAVE_FCNTL_H '
                  'HAVE_SYS_STAT_H HAVE_SYS_SELECT_H TIME_WITH_SYS_TIME HAVE_SYS_TIME_H '
                  'HAVE_MALLOC HAVE_MEMSET HAVE_MEMCPY HAVE_STRCHR HAVE_STRDUP HAVE_RENAME '
                  'HAVE_FD_SET HAVE_FD_ISSET HAVE_SOCKLEN_T HAVE_IN_ADDR_T HAVE_ARPA_INET_H').split()
        (inc/'cannaconf.h').write_text(''.join('#define '+name+' 1\n' for name in features))
        (inc/'canna/pubconf.h').write_text('#define CANNA_HAVE_STDINT_H 1\n#define CANNA_HAVE_INT32_T 1\n')
        flags=['-std=gnu89','-O2','-DCANNA_WCHAR16','-DSTANDALONE','-DUSE_MALLOC_FOR_BIG_ARRAY',
               '-I'+str(inc),'-I'+str(source/'lib/RK')]
        inputs=[]

        def run(command,tag,cwd=out,data=None):
            result=subprocess.run([str(x) for x in command],cwd=cwd,input=data,capture_output=True)
            (out/'logs'/(tag+'.stdout')).write_bytes(result.stdout)
            (out/'logs'/(tag+'.stderr')).write_bytes(result.stderr)
            if result.returncode:
                raise ValueError(tag+' failed: '+result.stderr[-3000:].decode(errors='replace'))
            return result.stdout

        objects=[]
        rk='tempdic permdic dicsw ngram bun context nword ncache dic util kana bits dd fq'.split()
        for folder,names in [('RK',rk),('RKindep',['cfuncs','basename','cksum','file','strops'])]:
            for name in names:
                src=source/'lib'/folder/(name+'.c');obj=out/'obj'/(name+'.o')
                inputs.append(src)
                run([cc,*flags,'-c',src,'-o',obj],'compile-'+name)
                objects.append(obj)
        library=out/'libRKhost.a'
        run(['ar','rcs',library,*objects],'archive')
        tools=out/'bin'
        for name,relative in [('forcpp','cmd/forcpp/forcpp.c'),('crxgram','cmd/crxgram/crxgram.c'),
                              ('mergeword','cmd/mergewd/mergewd.c'),('crxdic','cmd/crxdic/crxdic.c'),
                              ('crfreq','cmd/crfreq/crfreq.c'),('pod','dic/ideo/pubdic/pod.c')]:
            inputs.append(source/relative)
            run([cc,*flags,source/relative,library,'-o',tools/name],'link-'+name)
        grammar=out/'grammar';words=out/'words'
        for name in ('gram.code','gram.goto','main.code'):
            src=source/'dic/ideo/grammar'/name;inputs.append(src)
            shutil.copyfile(src,grammar/name)
        data=run([tools/'forcpp','-7'],'forcpp7',grammar,(grammar/'gram.code').read_bytes())
        data=run(['cpp','-traditional-cpp','-USX','-I'+str(grammar)],'cpp',grammar,data)
        data=run([tools/'forcpp','-8'],'forcpp8',grammar,data)
        (grammar/'cpp.gram').write_bytes(data)
        run([tools/'crxgram','-f','cpp.gram'],'grammar',grammar)
        (grammar/'fuzokugo.swd').write_bytes(run([tools/'mergeword','-s','cnj.swd'],'merge-grammar',grammar))
        run([tools/'crxdic','-g','-s','-o','fuzokugo.cbd','-D','cnj.bits','-n','fuzokugo','fuzokugo.swd'],
            'grammar-dictionary',grammar)
        pub=source/'dic/ideo/pubdic'
        parts=[pub/(name+'.p') for name in ('a','k','s','t','n','h','m','y','r','w','x')]
        inputs.extend(parts)
        data=run([tools/'pod','-','-p','-i','-2'],'pod',words,b''.join(p.read_bytes() for p in parts))
        (words/'iroha.t').write_bytes(run([tools/'mergeword'],'merge-iroha',words,data))
        run([tools/'crxdic','-D',grammar/'cnj.bits','-m','-o','iroha.cbd','-n','iroha','iroha.t'],'iroha',words)
        run([tools/'crfreq','-div','512','-o','iroha.cld','iroha.cbd','iroha.mwd'],'frequency',words)
        src=source/'dic/ideo/words/dics.dir';inputs.append(src)
        lines=src.read_bytes().splitlines(keepends=True)
        (words/'dics.dir').write_bytes(b''.join(line for line in lines if line.startswith(b'#') or
            not line.strip() or line.startswith((b'fuzokugo.cbd(',b'iroha.cbd(iroha.mwd)',b'iroha.cld(iroha.mwd)'))))
        files=[grammar/'fuzokugo.cbd',words/'iroha.cbd',words/'iroha.cld',words/'dics.dir']
        digest=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
        (out/'generation.json').write_text(json.dumps(dict(
            recipe_sha256=digest(Path(__file__)),
            input_hashes={str(p.relative_to(source)):digest(p) for p in inputs},
            generated={str(p.relative_to(out)):dict(bytes=p.stat().st_size,sha256=digest(p)) for p in files},
            compiler=run([cc,'--version'],'compiler').decode().splitlines()[0]),indent=2)+'\n')
        out.rename(output)
    print('Built Canna dictionaries:',output)
