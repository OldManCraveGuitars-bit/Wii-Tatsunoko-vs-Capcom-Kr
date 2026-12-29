"""No game data required. Exercises real AES, real VCDIFF, and failure cleanup."""
from pathlib import Path
import hashlib
import json
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'patcher'))
import patcher
import wii

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from build_payload import make_vwii_delta
ENCODER = os.environ.get('XDELTA_ENCODER')


def synthetic_iso(blocks=65):
    """Random hash headers prove we preserve bytes rather than regenerate them."""
    rng = random.Random(64311)
    part, start = 0x50000, 0x60000
    raw = bytearray(rng.randbytes(start + blocks*wii.CLUSTER + 1234))
    raw[:6] = b'STKJ08'
    struct.pack_into('>II', raw, 0x40000, 1, 0x40020//4)
    struct.pack_into('>II', raw, 0x40020, part//4, 0)
    raw[part+0x1F1] = 0
    title_id, key = bytes.fromhex('0001000053544b4a'), bytes(range(16))
    raw[part+0x1DC:part+0x1E4] = title_id
    raw[part+0x1BF:part+0x1CF] = wii.AES.new(wii.COMMON_KEY,wii.AES.MODE_CBC,title_id+bytes(8)).encrypt(key)
    struct.pack_into('>II', raw, part+0x2B8, (start-part)//4, blocks*wii.CLUSTER//4)
    plain = bytearray(wii.AES.new(key,wii.AES.MODE_CBC,raw[start+0x3D0:start+0x3E0]).decrypt(raw[start+wii.HEADER:start+wii.CLUSTER]))
    struct.pack_into('>II',plain,0x424,0x1000//4,36//4)
    struct.pack_into('>III',plain,0x1000,0x01000000,0,2)
    struct.pack_into('>III',plain,0x100C,1,0x2000//4,32)
    plain[0x1018:0x1022]=b'\x00file.bin\x00'
    raw[start+wii.HEADER:start+wii.CLUSTER]=wii.AES.new(key,wii.AES.MODE_CBC,raw[start+0x3D0:start+0x3E0]).encrypt(plain)
    return bytes(raw)


class NormalizationTest(unittest.TestCase):
    def test_cli_report_cannot_overwrite_input(self):
        with tempfile.TemporaryDirectory() as temp:
            source=Path(temp)/'original.iso'
            source.write_bytes(b'original')
            status=patcher.main(['--source',str(source),'--output',str(Path(temp)/'out.iso'),
                                 '--report',str(source)])
            self.assertEqual(status,1)
            self.assertEqual(source.read_bytes(),b'original')

    def test_round_trip_across_64_cluster_boundary_and_suffix(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            source, normalized, result = [folder/n for n in ('source.iso','norm','result.iso')]
            source.write_bytes(synthetic_iso())
            before = source.read_bytes()
            wii.transform(source, normalized)
            self.assertNotEqual(before, normalized.read_bytes())
            wii.transform(normalized, result, restore=True)
            self.assertEqual(before, result.read_bytes())
            self.assertEqual(before, source.read_bytes())
            dictionary = folder/'source.dictionary'
            wii.compact_source(normalized,dictionary)
            self.assertEqual(dictionary.read_bytes(),normalized.read_bytes()[:0x60000+65*wii.DATA]+
                             normalized.read_bytes()[0x60000+0x2000:0x60000+0x2020])

    def test_exclusive_creation_and_source_guard(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp)/'source.iso'
            source.write_bytes(synthetic_iso(1))
            with self.assertRaises(ValueError):
                wii.transform(source, source)
            output = Path(temp)/'keep.iso'
            output.write_bytes(b'keep')
            with self.assertRaises(FileExistsError):
                wii.transform(source, output)
            self.assertEqual(output.read_bytes(), b'keep')

    def test_bad_partition_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp)/'bad.iso'
            raw = bytearray(synthetic_iso(1))
            struct.pack_into('>I', raw, 0x50000+0x2BC, 0x7FFFFFFF)
            source.write_bytes(raw)
            with source.open('rb') as stream, self.assertRaises(ValueError):
                wii.info(stream)


@unittest.skipUnless(ENCODER and (ROOT/'payload/bin/xdelta3.exe').exists(), 'set XDELTA_ENCODER for full synthetic delta tests')
class ApplyTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.base = Path(cls.temp.name)
        cls.payload = cls.base/'payload'
        (cls.payload/'bin').mkdir(parents=True)
        cls.source, cls.target = cls.base/'source.iso', cls.base/'target.iso'
        cls.source.write_bytes(synthetic_iso(3))
        data = bytearray(cls.source.read_bytes())
        data[0x60000+0x700:0x60000+0x710] = b'KOREANPATCHTEST!\x00'
        cls.target.write_bytes(data)
        source_normal, target_normal = cls.base/'original.normal', cls.base/'target.normal'
        wii.transform(cls.source, source_normal)
        wii.transform(cls.target, target_normal)
        source_dictionary = cls.base/'source.dictionary'
        wii.compact_source(source_normal, source_dictionary)
        decoder = cls.payload/'bin/xdelta3.exe'
        shutil.copyfile(ROOT/'payload/bin/xdelta3.exe', decoder)
        delta = cls.payload/'korean-v1.01.xdelta'
        vwii = cls.base/'expected-vwii.iso'
        data[0] ^= 2
        data[17] ^= 1
        data[-1] ^= 15
        vwii.write_bytes(data)
        extra = cls.payload/'vwii-v1.02.bin'
        make_vwii_delta(cls.target, vwii, extra)
        subprocess.run([ENCODER,'-e','-s',str(source_dictionary),str(target_normal),str(delta)], check=True, capture_output=True)
        cls.manifest = dict(id=patcher.APP_ID,version=patcher.VERSION,normalization='wii-data-planes-fst-source-v1',required_free_bytes=0,
            source_iso=dict(bytes=cls.source.stat().st_size,sha256=wii.sha256(cls.source)),
            target_iso=dict(bytes=cls.target.stat().st_size,sha256=wii.sha256(cls.target)),
            vwii_iso=dict(bytes=vwii.stat().st_size,sha256=wii.sha256(vwii)),
            source_dictionary_sha256=wii.sha256(source_dictionary), target_normal_sha256=wii.sha256(target_normal),
            files=[dict(file=str(f.relative_to(cls.payload)).replace('\\','/'),bytes=f.stat().st_size,sha256=wii.sha256(f)) for f in (decoder,delta,extra)])
        cls.write_manifest()

    @classmethod
    def write_manifest(cls, **changes):
        (cls.payload/'manifest.json').write_text(json.dumps(dict(cls.manifest,**changes)),encoding='utf-8')

    @classmethod
    def tearDownClass(cls):
        # Windows antivirus may briefly retain an executed EXE after exit.
        for attempt in range(20):
            try:
                cls.temp.cleanup()
                break
            except PermissionError:
                if attempt==19:
                    raise
                time.sleep(0.2)

    def tearDown(self):
        self.write_manifest()
        self.assertFalse(list(self.base.glob('.tvckr-*')))

    def test_vwii_from_japanese_and_korean(self):
        for source in (self.source, self.target):
            output = self.base/('vwii-'+source.name)
            original = wii.sha256(source)
            progress = []
            receipt = patcher.apply(source, output, payload=self.payload, target='vwii',
                                    progress=progress.append)
            self.assertEqual(progress, sorted(progress))
            self.assertEqual(receipt['target'], 'vwii')
            self.assertEqual(receipt['source_iso_sha256'], original)
            self.assertEqual(wii.sha256(source), original)
            self.assertEqual(wii.sha256(output), self.manifest['vwii_iso']['sha256'])

    def test_wrong_mode_or_unrecognized_source(self):
        output = self.base/'bad-mode.iso'
        bad = self.base/'different.iso'
        bad.write_bytes(bytes(self.target.stat().st_size))
        for target, source in [('invalid', self.source), ('dolphin', self.target), ('vwii', bad)]:
            with self.assertRaises(ValueError):
                patcher.apply(source, output, payload=self.payload, target=target)
            self.assertFalse(output.exists())

    def test_vwii_final_guard(self):
        self.write_manifest(vwii_iso=dict(self.manifest['vwii_iso'], sha256='f'*64))
        output = self.base/'reject-vwii.iso'
        with self.assertRaisesRegex(RuntimeError, '최종 ISO 해시'):
            patcher.apply(self.target, output, payload=self.payload, target='vwii')
        self.assertFalse(output.exists())
        self.assertEqual(wii.sha256(self.target), self.manifest['target_iso']['sha256'])

    def test_vwii_malformed_diff(self):
        scratch, delta = self.base/'scratch', self.base/'delta'
        one = struct.pack('<QI', 0, 1) + b'x'
        for payload in (b'', bytes(4), struct.pack('<I', 257),
                        struct.pack('<I', 2) + one + one, struct.pack('<I', 1) + one + b'!',
                        struct.pack('<I', 1) + one[:-1], struct.pack('<IQI', 1, 4, 1) + b'x'):
            scratch.write_bytes(bytes(4))
            delta.write_bytes(payload)
            with self.assertRaises(ValueError):
                patcher.apply_vwii_delta(scratch, delta, lambda: None)
            self.assertEqual(scratch.stat().st_size, 4)

    def test_vwii_cancel_upgrade(self):
        event = threading.Event()
        output = self.base/'cancel-upgrade.iso'
        def log(message):
            if '표시 방식' in message:
                event.set()
        with self.assertRaises(patcher.Cancelled):
            patcher.apply(self.target, output, payload=self.payload, target='vwii',
                          log=log, cancel=event)
        self.assertFalse(output.exists())
        self.assertEqual(wii.sha256(self.target), self.manifest['target_iso']['sha256'])

    def test_full_apply_exact_hash_and_original_preserved(self):
        output = self.base/'success.iso'
        before = wii.sha256(self.source)
        result = patcher.apply(self.source,output,payload=self.payload)
        self.assertEqual(output.read_bytes(),self.target.read_bytes())
        self.assertEqual(result['sha256'],self.manifest['target_iso']['sha256'])
        self.assertEqual(wii.sha256(self.source),before)

    def test_wrong_source_rejected_and_no_output(self):
        bad = self.base/'wrong.iso'
        bad.write_bytes(b'wrong')
        output = self.base/'wrong-output.iso'
        with self.assertRaises(ValueError):
            patcher.apply(bad,output,payload=self.payload)
        self.assertFalse(output.exists())

    def test_final_hash_failure_leaves_no_output(self):
        self.write_manifest(target_iso=dict(self.manifest['target_iso'],sha256='0'*64))
        output = self.base/'bad-final.iso'
        with self.assertRaisesRegex(RuntimeError, '최종 ISO 해시'):
            patcher.apply(self.source,output,payload=self.payload)
        self.assertFalse(output.exists())

    def test_existing_output_preserved(self):
        output = self.base/'keep.iso'
        output.write_bytes(b'keep')
        with self.assertRaises(ValueError):
            patcher.apply(self.source,output,payload=self.payload)
        self.assertEqual(output.read_bytes(),b'keep')

    def test_cancel_during_normalization_cleans_workspace(self):
        event = threading.Event()
        def log(message):
            if 'Wii 데이터 준비' in message:
                event.set()
        output = self.base/'cancel.iso'
        with self.assertRaises(patcher.Cancelled):
            patcher.apply(self.source,output,payload=self.payload,log=log,cancel=event)
        self.assertFalse(output.exists())

    def test_payload_tamper_rejected(self):
        rows = [dict(r) for r in self.manifest['files']]
        rows[0]['sha256'] = 'f'*64
        self.write_manifest(files=rows)
        with self.assertRaises(ValueError):
            patcher.apply(self.source,self.base/'tampered.iso',payload=self.payload)

    def test_traversal_rejected(self):
        with self.assertRaises(ValueError):
            patcher.member(self.payload,'../../secret')


if __name__ == '__main__':
    unittest.main()
