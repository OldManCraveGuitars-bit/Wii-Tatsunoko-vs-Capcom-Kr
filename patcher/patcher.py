"""Standalone v1.01 patcher. Original inputs are opened read-only."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import queue
import shutil
import subprocess
import sys
import tempfile
import threading
import time

from wii import sha256, transform, compact_source

VERSION = '1.01'
APP_ID = 'Wii-Tatsunoko-vs-Capcom-Kr'
RESOURCES = Path(getattr(sys, '_MEIPASS', Path(__file__).resolve().parents[1]))


class Cancelled(Exception):
    pass


def member(base, name):
    base = Path(base).resolve()
    path = (base / name).resolve()
    if path == base or not path.is_relative_to(base):
        raise ValueError('패치 자료 경로가 올바르지 않습니다.')
    return path


def manifest_at(payload):
    data = json.loads((payload / 'manifest.json').read_text('utf-8'))
    if data['id'] != APP_ID or data['version'] != VERSION or data['normalization'] != 'wii-data-planes-fst-source-v1':
        raise ValueError('이 패처에 맞지 않는 패치 자료입니다.')
    return data


def check_cancel(event):
    if event is not None and event.is_set():
        raise Cancelled('취소했습니다. 원본 파일은 변경하지 않았습니다.')


def verify_files(payload, manifest, check=lambda: None):
    for row in manifest['files']:
        path = member(payload, row['file'])
        if not path.is_file() or path.stat().st_size != row['bytes'] or sha256(path, check) != row['sha256']:
            raise ValueError('패치 자료가 손상되었습니다: ' + row['file'])


def publish_file(temporary, destination):
    # Windows rename fails if the destination already exists (no overwrite).
    if os.name == 'nt':
        os.rename(temporary, destination)
    else:
        os.link(temporary, destination)
        Path(temporary).unlink()


def apply(source, output, *, payload=None, log=lambda value: None,
          progress=lambda value: None, cancel=None):
    payload = Path(payload or RESOURCES / 'payload').resolve()
    manifest = manifest_at(payload)
    source, output = Path(source).resolve(), Path(output).resolve()
    if source == output:
        raise ValueError('원본과 다른 새 ISO 파일을 지정하세요.')
    if not source.is_file() or source.suffix.lower() not in ('.iso', '.rvz'):
        raise ValueError('일본판 원본 ISO 또는 RVZ 파일을 선택하세요.')
    if output.suffix.lower() != '.iso':
        raise ValueError('출력 파일의 확장자는 .iso여야 합니다.')
    if output.exists() or output.is_symlink():
        raise ValueError('출력 파일이 이미 있습니다. 다른 이름을 지정하세요.')
    if not output.parent.is_dir():
        raise ValueError('출력 폴더가 없습니다. 기존 폴더를 선택하세요.')
    required = manifest['required_free_bytes']
    if shutil.disk_usage(output.parent).free < required:
        raise ValueError('출력 드라이브에 12 GiB 이상의 여유 공간이 필요합니다.')
    check = lambda: check_cancel(cancel)
    log('패치 자료 무결성 확인 중…')
    verify_files(payload, manifest, check)
    progress(3)
    workspace = Path(tempfile.mkdtemp(prefix='.tvckr-v1.01-', dir=output.parent)).resolve()
    start = time.monotonic()

    def run(args):
        check()
        with (workspace / 'tool.log').open('w+b') as capture:
            process = subprocess.Popen([str(x) for x in args], cwd=workspace,
                stdout=capture, stderr=subprocess.STDOUT,
                creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
            try:
                while process.poll() is None:
                    check()
                    time.sleep(0.1)
                if process.returncode:
                    if process.returncode & 0xFFFFFFFF in (0xC0000135, 0xC000007B):
                        raise RuntimeError('RVZ 변환 도구의 Windows 런타임이 없습니다. '
                            'README의 Microsoft Visual C++ x64 런타임을 설치하거나 ISO 원본을 선택하세요.')
                    capture.seek(max(0, capture.seek(0, 2) - 2000))
                    raise RuntimeError('디스크 처리 도구 오류: ' + capture.read().decode('utf-8', 'replace'))
            finally:
                if process.poll() is None:
                    process.terminate()
                    try:
                        process.wait(timeout=10)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait()

    try:
        iso = source
        if source.suffix.lower() == '.rvz':
            with source.open('rb') as stream:
                if stream.read(4) != b'RVZ\x01':
                    raise ValueError('올바른 RVZ 파일이 아닙니다.')
            log('원본 RVZ를 작업용 ISO로 풀고 있습니다…')
            iso = workspace / 'source.iso'
            run([payload / 'bin/DolphinTool.exe', 'convert', '-u', workspace / 'dolphin-user',
                 '-i', source, '-o', iso, '-f', 'iso'])
        check()
        log('일본판 원본 ISO SHA-256 확인 중…')
        expected = manifest['source_iso']
        if iso.stat().st_size != expected['bytes'] or sha256(iso, check, lambda v: progress(5 + 15*v)) != expected['sha256']:
            raise ValueError('대상 원본 해시와 다릅니다. STKJ08 일본판 무수정 원본이 필요합니다.')
        normalized = workspace / 'source.normal'
        log('원본 Wii 데이터 준비 중…')
        transform(iso, normalized, check=check, progress=lambda v: progress(20 + 15*v))
        if iso != source:
            iso.unlink()
        original = workspace / 'source.dictionary'
        compact_source(normalized, original, check=check)
        normalized.unlink()
        if sha256(original, check) != manifest['source_dictionary_sha256']:
            raise RuntimeError('원본 Wii 데이터 준비 결과가 일치하지 않습니다.')
        log('v1.01 한국어 변경분 적용 중…')
        patched = workspace / 'target.normal'
        run([payload / 'bin/xdelta3.exe', '-d', '-s', original,
             payload / 'korean-v1.01.xdelta', patched])
        if patched.stat().st_size != manifest['target_iso']['bytes'] or sha256(patched, check) != manifest['target_normal_sha256']:
            raise RuntimeError('변경분 적용 결과 검증에 실패했습니다.')
        original.unlink()
        progress(60)
        log('Wii 디스크 암호화와 원본 구조 복원 중…')
        final = workspace / 'korean.iso'
        transform(patched, final, restore=True, check=check, progress=lambda v: progress(60 + 25*v))
        patched.unlink()
        log('최종 ISO SHA-256 확인 중…')
        digest = sha256(final, check, lambda v: progress(85 + 14*v))
        if final.stat().st_size != manifest['target_iso']['bytes'] or digest != manifest['target_iso']['sha256']:
            raise RuntimeError('최종 ISO 해시가 다릅니다. 출력 파일을 게시하지 않았습니다.')
        check()
        publish_file(final, output)
        receipt = dict(version=VERSION, output=output.name, bytes=output.stat().st_size,
                       sha256=digest, source_iso_sha256=expected['sha256'],
                       source_unchanged=True, elapsed_seconds=round(time.monotonic()-start, 2))
        # The verified game is usable even when writing optional metadata fails.
        try:
            with output.with_suffix('.patch-info.json').open('x', encoding='utf-8') as stream:
                json.dump(receipt, stream, ensure_ascii=False, indent=2)
        except OSError as error:
            log('ISO 완료. 별도 검증 기록 저장 생략: ' + str(error))
        progress(100)
        log('완료: ' + str(output))
        log('SHA-256: ' + digest)
        return receipt
    finally:
        # Only this invocation's unique, resolved temporary directory is removed.
        if workspace.parent == output.parent and workspace.name.startswith('.tvckr-v1.01-'):
            try:
                shutil.rmtree(workspace)
            except OSError as error:
                log('임시 폴더 정리 실패: ' + str(workspace) + ' · ' + str(error))


def gui():
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk
    root = tk.Tk()
    root.title('타츠노코 vs. 캡콤 비공식 한글판 v1.01')
    root.geometry('820x615')
    root.minsize(740, 560)
    root.option_add('*Font', ('맑은 고딕', 10))
    frame = ttk.Frame(root, padding=22)
    frame.pack(fill='both', expand=True)
    ttk.Label(frame, text='타츠노코 vs. 캡콤  |  한국어 패치 v1.01', font=('맑은 고딕', 17, 'bold')).pack(anchor='w')
    ttk.Label(frame, text='Wii 일본판 STKJ08 · ISO / RVZ 입력 → 검증된 한글 ISO 출력').pack(anchor='w', pady=(5, 16))
    ttk.Label(frame, text='비공식 한글판 정식 버전 · 출력 드라이브에 12 GiB 이상 확보하세요.\n원본을 보존합니다. 일부 음성 원문·가사·표시 시점은 추가 검수가 남아 있습니다.',
              foreground='#555555').pack(anchor='w', pady=(0, 16))
    source_var, output_var = tk.StringVar(), tk.StringVar()
    events, cancellation = queue.Queue(), threading.Event()
    busy = False
    widgets = []

    def source_dialog():
        name = filedialog.askopenfilename(title='일본판 원본 선택', filetypes=[('Wii ISO / RVZ', '*.iso *.rvz'), ('모든 파일', '*.*')])
        if name:
            source_var.set(name)
            output_var.set(str(Path(name).with_name('Tatsunoko-vs-Capcom-Kr-v1.01.iso')))

    def output_dialog():
        name = filedialog.asksaveasfilename(title='새 한글 ISO 저장 위치', defaultextension='.iso',
                 initialfile='Tatsunoko-vs-Capcom-Kr-v1.01.iso', filetypes=[('Wii ISO', '*.iso')])
        if name:
            output_var.set(name)

    for title, variable, command in [('원본 파일', source_var, source_dialog), ('한글판 저장', output_var, output_dialog)]:
        ttk.Label(frame, text=title).pack(anchor='w')
        row = ttk.Frame(frame)
        row.pack(fill='x', pady=(3, 10))
        entry = ttk.Entry(row, textvariable=variable)
        entry.pack(side='left', fill='x', expand=True)
        button = ttk.Button(row, text='찾아보기', command=command)
        button.pack(side='left', padx=(8, 0))
        widgets.extend([entry, button])
    progress_var = tk.DoubleVar()
    ttk.Progressbar(frame, variable=progress_var, maximum=100).pack(fill='x', pady=(5, 10))
    log_box = tk.Text(frame, height=9, wrap='word', state='disabled', bg='#f5f5f5', relief='solid', borderwidth=1)
    log_box.pack(fill='both', expand=True)
    controls = ttk.Frame(frame)
    controls.pack(fill='x', pady=(14, 0))

    def append(value):
        log_box.configure(state='normal')
        log_box.insert('end', value + '\n')
        log_box.see('end')
        log_box.configure(state='disabled')

    def start():
        nonlocal busy
        if busy:
            return
        source, output = source_var.get().strip(), output_var.get().strip()
        if not source or not output:
            messagebox.showerror('파일 선택', '원본과 저장 위치를 지정하세요.')
            return
        busy = True
        cancellation.clear()
        progress_var.set(0)
        for widget in widgets + [start_button]:
            widget.configure(state='disabled')
        cancel_button.configure(state='normal')

        def worker():
            try:
                result = apply(source, output, log=lambda v: events.put(('log', v)),
                               progress=lambda v: events.put(('progress', v)), cancel=cancellation)
                events.put(('done', result))
            except Cancelled as error:
                events.put(('cancelled', str(error)))
            except Exception as error:
                events.put(('error', str(error)))
        threading.Thread(target=worker, daemon=False).start()

    start_button = ttk.Button(controls, text='한국어 패치 시작', command=start)
    start_button.pack(side='right')
    cancel_button = ttk.Button(controls, text='작업 취소', command=cancellation.set, state='disabled')
    cancel_button.pack(side='right', padx=8)
    ttk.Label(controls, text='원본 / 결과물 SHA-256 자동 대조', foreground='#555555').pack(side='left')

    def poll():
        nonlocal busy
        try:
            while True:
                kind, value = events.get_nowait()
                if kind == 'log':
                    append(value)
                elif kind == 'progress':
                    progress_var.set(value)
                else:
                    busy = False
                    for widget in widgets + [start_button]:
                        widget.configure(state='normal')
                    cancel_button.configure(state='disabled')
                    if kind == 'done':
                        messagebox.showinfo('패치 완료', '한글 ISO를 만들고 최종 해시를 확인했습니다.\n' + output_var.get())
                    elif kind == 'error':
                        append('오류: ' + value)
                        messagebox.showerror('패치 중단', value)
                    else:
                        append(value)
        except queue.Empty:
            pass
        root.after(100, poll)

    def close():
        if busy:
            cancellation.set()
            append('취소 처리 중입니다. 작업이 끝나면 창을 닫을 수 있습니다.')
        else:
            root.destroy()
    root.protocol('WM_DELETE_WINDOW', close)
    poll()
    root.mainloop()


def main(argv=None):
    parser = argparse.ArgumentParser(description='Wii Tatsunoko vs. Capcom Korean v1.01')
    parser.add_argument('--source')
    parser.add_argument('--output')
    parser.add_argument('--report', help='CLI result JSON path')
    parser.add_argument('--self-test', action='store_true', help='Verify embedded payload hashes')
    args = parser.parse_args(argv)
    if not args.self_test and not args.source and not args.output:
        gui()
        return 0
    try:
        if args.report:
            report = Path(args.report).resolve()
            if report.exists() or report.is_symlink():
                raise ValueError('검증 기록 파일이 이미 있습니다. 새 파일 이름을 지정하세요.')
            if any(report == Path(v).resolve() for v in (args.source,args.output) if v):
                raise ValueError('검증 기록 경로는 원본·결과 파일과 달라야 합니다.')
        if args.self_test:
            payload = RESOURCES / 'payload'
            verify_files(payload, manifest_at(payload))
            result = dict(passed=True, version=VERSION, payload_integrity=True)
        else:
            if not args.source or not args.output:
                parser.error('--source and --output must be provided together')
            result = dict(passed=True, **apply(args.source, args.output,
                            log=lambda value: print(value, flush=True) if sys.stdout else None))
        status = 0
    except Exception as error:
        result, status = dict(passed=False, error=str(error)), 1
    if args.report:
        try:
            with Path(args.report).open('x',encoding='utf-8') as stream:
                json.dump(result,stream,ensure_ascii=False,indent=2)
        except OSError as error:
            status = 1
            if sys.stderr:
                print('검증 기록을 저장하지 못했습니다: ' + str(error),file=sys.stderr)
    if sys.stdout:
        print(json.dumps(result, ensure_ascii=False), flush=True)
    return status


if __name__ == '__main__':
    raise SystemExit(main())
