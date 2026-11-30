"""Build v0.9.5 payload from hash-verified original/final ISO images."""
from pathlib import Path
import argparse
import json
import shutil
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'patcher'))
from wii import sha256,transform,compact_source


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('source','target','xdelta','dolphin'):
        p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--output',type=Path,default=ROOT/'payload')
    args=p.parse_args()
    expected=json.loads((ROOT/'release-manifest.json').read_text('utf-8'))
    if args.output.exists():
        p.error('output directory already exists; choose a new one')
    for path,key in ((args.source,'source_iso'),(args.target,'target_iso')):
        if path.stat().st_size!=expected[key]['bytes'] or sha256(path)!=expected[key]['sha256']:
            p.error('ISO does not match release manifest: '+str(path))
    pinned={row['file']:row for row in expected['files']}
    for path,name in ((args.xdelta,'bin/xdelta3.exe'),(args.dolphin,'bin/DolphinTool.exe')):
        if sha256(path)!=pinned[name]['sha256']:
            p.error('tool binary differs from pinned release: '+str(path))
    output=args.output.resolve()
    (output/'bin').mkdir(parents=True)
    shutil.copyfile(args.xdelta,output/'bin/xdelta3.exe')
    shutil.copyfile(args.dolphin,output/'bin/DolphinTool.exe')
    with tempfile.TemporaryDirectory(prefix='.tvckr-payload-',dir=output) as temp:
        work=Path(temp).resolve()
        assert work.parent==output and work.name.startswith('.tvckr-payload-')
        original=work/'source.normal'
        dictionary=work/'release-v0.9.5-original.dictionary'
        target=work/'release-v0.9.5-target.normal'
        print('Normalizing original...',flush=True)
        transform(args.source,original)
        compact_source(original,dictionary)
        original.unlink()
        if sha256(dictionary)!=expected['source_dictionary_sha256']:
            raise RuntimeError('source dictionary mismatch')
        print('Normalizing target...',flush=True)
        transform(args.target,target)
        if sha256(target)!=expected['target_normal_sha256']:
            raise RuntimeError('target normalization mismatch')
        print('Encoding VCDIFF...',flush=True)
        subprocess.run([str(args.xdelta.resolve()),'-e','-6','-B','2147483648','-W','16777216',
            '-s',str(dictionary),str(target),str(output/'korean-v0.9.5.xdelta')],check=True)
    expected['files']=[dict(file=str(f.relative_to(output)).replace('\\','/'),bytes=f.stat().st_size,
                            sha256=sha256(f)) for f in sorted(output.rglob('*')) if f.is_file()]
    (output/'manifest.json').write_text(json.dumps(expected,indent=2)+'\n',encoding='utf-8')
    print('Payload ready:',output,flush=True)


if __name__=='__main__':
    main()
