"""Download exact upstream source revisions listed next to this script.

Usage: python fetch_dolphin_sources.py [destination]
The two Windows binary dependency repositories can be obtained with the Git
submodule command in THIRD_PARTY.md; their pinned URLs are also in the manifest.
"""
from pathlib import Path
import concurrent.futures
import hashlib
import json
import sys
import urllib.request

base = Path(__file__).resolve().parent
destination = Path(sys.argv[1] if len(sys.argv)>1 else 'dolphin-corresponding-sources')
destination.mkdir(parents=True,exist_ok=True)
rows=json.loads((base/'dolphin-submodules.json').read_text('utf-8'))

def fetch(row):
    name=row['path'].replace('/','_')+'-'+row['sha']+'.tar.gz'
    path=destination/name
    if not path.exists():
        urllib.request.urlretrieve(row['source_archive'],path)
    return dict(file=name,sha256=hashlib.file_digest(path.open('rb'),'sha256').hexdigest())

if __name__=='__main__':
    results=[]
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for result in pool.map(fetch,rows):
            results.append(result)
            print(result['file'],flush=True)
    (destination/'SHA256.json').write_text(json.dumps(results,indent=2),encoding='utf-8')
