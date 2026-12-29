# ryu-lang (`ryuc`)

C++20 へトランスパイルして実行・ビルドする独自プログラミング言語コンパイラ `ryuc` のリポジトリです。
外部ディレクトリ（`~/.local/opt/ryu-lang` など）にランタイムや標準モジュールを配置せず、`~/.local/bin/ryuc` 単体バイナリでの起動・配布を目標に構成しています。

## 特徴

- **単一バイナリ指向のビルド**: `tools/gen_embedded.py` でランタイムおよび標準モジュールを `build/embedded_assets.hpp` へバイト配列として埋め込みます。
- **インデント / ブロック両対応の構文**: Python 風のインデントブロックと `{ ... }` ブロックの両方に対応し、`with open(...) as f:` 構文をサポートします。
- **変数宣言の簡素化**: `let` キーワード（`KwLet`）は廃止方向で整理し、通常の代入文へ一本化しています。
- **組み込み標準モジュール**: `os`（`getcwd`, `getenv`, `system`, `path.exists`, `path.expanduser`）、`json`、`datetime`、`time` を備えています。
- **エディタ設定の分離**: Nano 用シンタックス定義（`ryu.nanorc`）は `~/.nano/` に分離して配置できます。

## ディレクトリ構成

```text
ryu-lang/
├── .gitignore
├── Makefile
├── README.md
├── .github/
│   └── workflows/
│       └── build.yml
├── bin/
│   └── ryuc.cpp
├── src/
│   └── codegen_cpp.cpp
├── include/
│   ├── ast.hpp
│   ├── codegen_cpp.hpp
│   ├── pkg_manager.hpp
│   ├── ryu_frontend.hpp
│   └── type_checker.hpp
├── runtime/
│   └── ryu_runtime.hpp
├── images/
│   ├── logo.png
│   └── banner.png
├── import/
│   ├── import.hpp
│   └── modules/
│       ├── datetime/datetime.hpp
│       ├── json/json.hpp 
│       ├── os/os.hpp
│       ├── pathlib/pathlib.hpp
│       ├── random/random.hpp
│       ├── re/re.hpp 
│       ├── sys/sys.hpp
│       ├── time/time.hpp
│       ├── typing/typing.hpp
│       └── zoneinfo/zoneinfo.hpp
└── scripts/
    ├── make_installer.sh
    ├── gen_embedded.py
    ├── resize_logo.py
    └── show_module.py
```

