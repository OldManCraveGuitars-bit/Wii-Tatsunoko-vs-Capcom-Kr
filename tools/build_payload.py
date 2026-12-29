"""Build v1.02 payload from hash-verified Japanese, Dolphin and vWii ISOs."""
from pathlib import Path
import argparse
import json
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'patcher'))
from wii import sha256,transform,compact_source


def make_vwii_delta(base, vwii, destination):
    """Encode differing bytes, joining runs separated by at most 15 equal bytes."""
    if base.stat().st_size != vwii.stat().st_size:
        raise ValueError('ISO length mismatch')
    rows = []
    with base.open('rb') as left, vwii.open('rb') as right:
        offset = 0
        while a := left.read(4 * 1024 * 1024):
            b = right.read(len(a))
            if a != b:
                for i, (x, y) in enumerate(zip(a, b)):
                    if x == y:
                        continue
                    pos = offset + i
                    if not rows or pos - end > 15:
                        rows.append((pos, bytearray()))
                        end = pos
                    buf = rows[-1][1]
                    buf.extend(bytes(pos - end))
                    buf.append(x ^ y)
                    end = pos + 1
            offset += len(a)
    if not 1 <= len(rows) <= 256 or any(len(buf) > 2 * 1024 * 1024 for _, buf in rows):
        raise ValueError('Unexpected vWii delta layout')
    with destination.open('xb') as out:
        out.write(struct.pack('<I', len(rows)))
        for pos, buf in rows:
            out.write(struct.pack('<QI', pos, len(buf)))
            out.write(buf)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('source','target','vwii','xdelta','dolphin'):
        p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--output',type=Path,default=ROOT/'payload')
    args=p.parse_args()
    expected=json.loads((ROOT/'release-manifest.json').read_text('utf-8'))
    if args.output.exists():
        p.error('output directory already exists; choose a new one')
    for path,key in ((args.source,'source_iso'),(args.target,'target_iso'),(args.vwii,'vwii_iso')):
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
    diff = output/'vwii-v1.02.bin'
    make_vwii_delta(args.target, args.vwii, diff)
    if sha256(diff) != pinned[diff.name]['sha256']:
        raise RuntimeError('vWii delta mismatch')
    with tempfile.TemporaryDirectory(prefix='.tvckr-payload-',dir=output) as temp:
        work=Path(temp).resolve()
        assert work.parent==output and work.name.startswith('.tvckr-payload-')
        original=work/'source.normal'
        dictionary=work/'release-v1.01-original.dictionary'
        target=work/'release-v1.01-target.normal'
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
            '-s',str(dictionary),str(target),str(output/'korean-v1.01.xdelta')],check=True)
    expected['files']=[dict(file=str(f.relative_to(output)).replace('\\','/'),bytes=f.stat().st_size,
                            sha256=sha256(f)) for f in sorted(output.rglob('*')) if f.is_file()]
    (output/'manifest.json').write_text(json.dumps(expected,indent=2)+'\n',encoding='utf-8')
    print('Payload ready:',output,flush=True)


if __name__=='__main__':
    main()
