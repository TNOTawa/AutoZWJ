# ビルドガイド

[简体中文](../zh/build.md) | [English](../en/build.md) | 日本語

## 必要なツールと依存関係

| ツール | バージョン | 補足 |
|--------|------------|------|
| MinGW-w64 | g++ 15.2 以降（C++20 対応） | プラグインを静的リンクでビルドします。 |
| CMake | 3.20 以降 | ビルドシステム |
| AviUtl2 SDK | Git サブモジュール `aviutl2_sdk`（上流の `main` を追跡するミラー） | ヘッダーはサブモジュール内の `include/aviutl2_sdk/` にあります。 |
| Dear ImGui | docking ブランチの固定リビジョン | ソースは `src/thirdparty/imgui/` にあります。リビジョンは [VENDOR.md](../../src/thirdparty/imgui/VENDOR.md) を参照してください。 |
| DirectX 11 SDK | Windows に付属 | |

## ビルド

リポジトリをクローンしたら、ルートディレクトリで SDK のサブモジュールを初期化します。

```powershell
git submodule update --init
```

ローカル開発では Debug ビルドを使います。生成物にはすべてのデバッグ情報が含まれ、サイズは約 20 MB です。

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -G "MinGW Makefiles"
cmake --build build
```

MinGW Makefiles では、一つのビルドディレクトリにつき一つのビルドタイプを使います。同じディレクトリで Debug と Release を切り替えるときは、`-DCMAKE_BUILD_TYPE` を指定して構成コマンドを再実行します。

生成物は `build/AutoZWJ.aux2` です。

## バージョンとリリース

バージョンは `CMakeLists.txt` の `project(AutoZWJ VERSION x.y.z)` で定義します。CMake は `src/version.rc.in` からファイルバージョンや作者 TNOTawa などの DLL メタデータを生成します。

リリースするときは `project()` のバージョンを変更し、コミットしてプッシュします。その後、同じバージョンの `v*` タグを作ってプッシュします。たとえば 0.2.7 なら、`git tag v0.2.7`、`git push origin v0.2.7` の順に実行します。

[GitHub Actions のワークフロー](../../.github/workflows/build.yml)は、タグと CMake のバージョンが一致することを確認します。その後、MSYS2 UCRT64 と Ninja で Release ビルドを行い、`AutoZWJ.aux2` を GitHub Release に添付します。

## ソースコードの構成

```
.github/workflows/build.yml      # タグのプッシュ時に Release をビルドして公開
aviutl2_sdk/                     # AviUtl2 SDK サブモジュール。ヘッダーは include/aviutl2_sdk/
src/
├── plugin.h/cpp                    # プラグインの入口、コールバック登録、生成、レイヤー割り当て、変数の設定
├── i18n/
│   ├── i18n.h/cpp                  # 実行時の翻訳処理（tr/tr_str/tr_fmt）
│   └── lang/
│       ├── zh-CN.ini               # 簡体字中国語の言語ファイル（キーは中国語の原文）
│       ├── en.ini                   # 英語の言語ファイル
│       └── ja.ini                  # 日本語の言語ファイル
├── parsers/
│   ├── rpp/rpp_parser.h/cpp        # REAPER .rpp パーサー
│   ├── midi/midi_parser.h/cpp      # SMF .mid パーサー
│   ├── ust/ust_parser.h/cpp        # UTAU .ust パーサー
│   ├── ustx/ustx_parser.h/cpp      # OpenUTAU .ustx パーサー
│   ├── lrc/lrc_parser.h/cpp        # LRC 歌詞パーサー
│   └── tempo_convert.h             # tempo_map から BPM_INFO[] への共通変換（ヘッダーのみ）
├── codec/codec.h/cpp               # 文字コード変換（UTF-8、ワイド文字列、CP932）
├── chain/template_chain.h/cpp      # テンプレートのエフェクトチェーンの抽出と解析
├── generation/generation.h/cpp     # 生成するオブジェクトを計算
├── effect/effect_dict.h/cpp        # ExEdit2 のエフェクト名とパラメータ名
├── script/
│   ├── expr_evaluator.h            # 再帰下降で式を評価（ヘッダーのみ）
│   └── variable_subst.h            # $var$ の変数置換（ヘッダーのみ）
├── application/
│   ├── import_service.h/cpp        # ファイル形式に応じてパーサーを呼び出す
│   └── project_controller.h/cpp    # プロジェクトの選択と履歴
├── adapters/
│   └── project_file_store.h/cpp    # プロジェクト設定と履歴の読み書き
├── ui/
│   ├── file_picker.h/cpp           # Win32 ファイル選択ダイアログ
│   ├── imgui_window.h/cpp          # Dear ImGui と DX11 の独立ウィンドウ
│   ├── ui_config.h                 # 画面のフォント、色、テーマ
│   ├── ui_components.h/cpp         # トラックツリー、読み込み画面、設定画面
│   └── effect_chain_editor.h/cpp   # パラメータのベイク、変数、プリセットの挿入位置
├── tools/
│   └── tempo/tempo_apply.h/cpp     # BPM グリッドの同期
├── version.rc.in                   # バージョンと作者を記録する VERSIONINFO テンプレート
└── thirdparty/imgui/               # 同梱の Dear ImGui docking ソース（バージョン固定）
```

## 設計の概要

### テンプレートからの生成

タイムラインにオブジェクトを配置し、設定を済ませてからテンプレートとして選びます。新しいオブジェクトはエフェクトチェーンを引き継ぎ、再生位置、速度、ループ設定などが置き換わります。素材の種類が違っても、同じ手順で生成できます。

### 読み込みと生成

まずプロジェクトを読み込んでトラックをプレビューします。テンプレートを選んだら、**「[AutoZWJ] インポート設定...」** で生成対象を決めます。

### 空のトラック

トラックツリーでは空のトラックを灰色で表示します。生成時は読み飛ばします。

### 文字コード

| ファイルまたはインターフェース | 文字コード |
|-------------------------------|------------|
| `.object` ファイル | UTF-8 |
| プラグイン API の名前 | ワイド文字列（`LPCWSTR`） |
| プラグイン API の Alias | UTF-8（`LPCSTR`） |
| `PROJECT_FILE` のキーと値 | UTF-8 |
| RPP ファイル | CP932 または UTF-8（自動判定して変換） |

### Alias の書き込みと読み戻し

`create_object_from_alias()` でオブジェクトを作り、`get_object_alias()` で読み戻すと、AviUtl2 は標準外のセクションを取り除きます。独自データは `PROJECT_FILE` に保存します。

### C++20

`tr_fmt` は `std::format` で翻訳文字列を整形し、画面の色は `constexpr` で計算します。CMake はビルド時に `configure_file()` で言語ファイルを埋め込みます。

## 参考

- [AviUtl2 / AviUtl ExEdit2 Plugin SDK](https://spring-fragrance.mints.ne.jp/aviutl/)
- [Dear ImGui](https://github.com/ocornut/imgui)
