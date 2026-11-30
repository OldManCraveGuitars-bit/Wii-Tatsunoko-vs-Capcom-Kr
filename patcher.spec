# Run from the repository root: python -m PyInstaller --noconfirm patcher.spec
a = Analysis(['patcher/patcher.py'], pathex=['patcher'], binaries=[],
    datas=[('payload', 'payload'), ('licenses', 'licenses'), ('THIRD_PARTY.md', '.')],
    hiddenimports=['Crypto.Cipher.AES', 'Crypto.Util._cpu_features'],
    hookspath=[], hooksconfig={}, runtime_hooks=[], excludes=[], noarchive=False)
pyz = PYZ(a.pure)
exe = EXE(pyz, a.scripts, a.binaries, a.datas, [],
    name='Wii-Tatsunoko-vs-Capcom-Kr-Patcher-v0.9.5', debug=False,
    bootloader_ignore_signals=False, strip=False, upx=False, console=False,
    disable_windowed_traceback=False)
