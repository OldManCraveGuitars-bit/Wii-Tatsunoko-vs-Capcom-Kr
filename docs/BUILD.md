# 패처 빌드

Windows x64와 Python 3.13을 사용했습니다. 게임 원본은 Git에 포함하지 않습니다.

```powershell
python -m pip install -r requirements.txt
```

## 변경분 만들기

대상 일본판 원본 ISO와 README의 해시에 맞는 최종 한글 ISO, Xdelta 3.2.1 Windows x64,
DolphinTool 2609b Windows x64를 준비합니다. 외부 도구의 정확한 SHA-256은
`release-manifest.json`, 라이선스와 소스 링크는 `THIRD_PARTY.md`에 있습니다.

```powershell
python tools/build_payload.py --source original.iso --target korean.iso `
  --xdelta C:/tools/xdelta3.exe --dolphin C:/tools/DolphinTool.exe
python -m PyInstaller --noconfirm patcher.spec
```

`payload/`가 이미 있으면 다른 새 출력 폴더를 사용하거나 본인이 만든 이전 빌드 자료를 정리하세요.
변경분 생성에는 약 16 GiB 이상의 RAM과 20 GiB 이상의 임시 여유 공간을 권장합니다.
EXE 사용자의 요구 공간은 12 GiB이며 빌드할 때와 다릅니다.

패처가 사용하는 원본 사전은 DATA 파티션의 복호화된 파일 목록을 따라 원본 파일을 이어 붙인 데이터입니다.
비어 있는 디스크 영역을 빼서 변경분 크기를 줄입니다. 적용 대상은 손실 없는 정규화 디스크이며,
그 결과를 원래 Wii 클러스터 암호화 구조로 복원한 뒤 전체 ISO SHA-256을 확인합니다.
정규화 중간 파일 자체는 게임에서 실행하는 이미지가 아닙니다.

## 검증

```powershell
$env:XDELTA_ENCODER = 'C:/tools/xdelta3.exe'
python -m unittest discover -s tests -v
python patcher/patcher.py --self-test --report payload-check.json
.\dist\Wii-Tatsunoko-vs-Capcom-Kr-Patcher-v0.9.5.exe --self-test --report exe-check.json
.\dist\Wii-Tatsunoko-vs-Capcom-Kr-Patcher-v0.9.5.exe `
  --source original.rvz --output korean.iso --report apply-check.json
```

`XDELTA_ENCODER`와 `payload/bin/xdelta3.exe`가 있어야 실제 VCDIFF 합성 테스트까지 실행합니다.
배포 검증에서는 이 테스트가 생략되지 않았습니다.

`runtime/`은 네이티브 후킹 구현의 참조 소스입니다. 새 런타임을 게임에 연결하려면 별도의
원본 자원 추출·한글 글꼴/자막 팩·주소/아카이브 검증 과정이 필요합니다.
이 저장소의 EXE 빌드 절차가 게임 전체 번역 제작 환경을 재구성하는 절차는 아닙니다.
