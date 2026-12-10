<p align="center">
  <a href="../../README.md">English</a> |
  <a href="../zh/README.md">简体中文</a> |
  日本語
</p>

<p align="center">
  <img src="../images/logo.svg" alt="AutoZWJ" width="180">
</p>

<h1 align="center">AutoZWJ</h1>

<p align="center">
  音MAD・YTPMVの素材を曲に合わせて配置する AviUtl2 プラグインです。
</p>

<p align="center">
  <a href="https://github.com/TNOTawa/AutoZWJ/releases/latest">
    <img src="https://img.shields.io/github/v/release/TNOTawa/AutoZWJ?display_name=tag" alt="最新バージョン">
  </a>
  <a href="https://github.com/TNOTawa/AutoZWJ/blob/main/LICENSE">
    <img src="https://img.shields.io/github/license/TNOTawa/AutoZWJ" alt="ライセンス">
  </a>
  <a href="https://github.com/TNOTawa/AutoZWJ/releases/latest">
    <img src="https://img.shields.io/github/downloads/TNOTawa/AutoZWJ/total" alt="ダウンロード数">
  </a>
  <a href="https://github.com/TNOTawa/AutoZWJ">
    <img src="https://img.shields.io/github/stars/TNOTawa/AutoZWJ" alt="Stars">
  </a>
  <img src="https://img.shields.io/github/last-commit/TNOTawa/AutoZWJ" alt="最終コミット">
</p>

AutoZWJ は REAPER（`.rpp`）、MIDI（`.mid`）、UTAU（`.ust`）、OpenUTAU（`.ustx`）、LRC 歌詞（`.lrc`）を読み込みます。AviUtl2 のタイムラインでオブジェクトをテンプレートに選ぶと、読み込んだファイルのタイミングに合わせてオブジェクトを一括生成できます。

## 機能

- 生成したオブジェクトは、テンプレートのエフェクトとパラメータを引き継ぎます。テンプレートより下に配置し、空いているレイヤーを再利用します。
- 複数のテンプレートを使うときは、**「順次切替」**、**「ランダム」**、**「コードマップ」**、**「アニメーションシーケンス [beta]」** から選べます。
- エフェクトチェーンエディタでテンプレートのエフェクトを確認できます。ベイクしたいパラメータを選び、固定値や変数、`$note.velocity$ / 127 * 200` のような式を指定します。
- オブジェクトの長さを音符に合わせたり、次の音符まで伸ばしたり、固定フレーム数にしたりできます。音符の間だけに配置することも、最終フレームを止めて次の音符まで伸ばすこともできます。
- オブジェクトを交互に反転させたり、同時に鳴る音符の扱いを指定したり、奇数番目と偶数番目のオブジェクトを別のレイヤーに配置したりできます。
- MIDI や REAPER のテンポマップを AviUtl2 の BPM グリッドに反映できます。
- 画面表示は簡体字中国語、英語、日本語に対応しています。初回起動時は AviUtl2 の表示言語を調べます。
- 現在のシーンからフレームレートと解像度を取得し、インポート設定を保存します。

## インストール

### AviUtl2 Catalog からインストール

[AviUtl2 Catalog](https://github.com/Neosku/aviutl2-catalog) からインストールできます。更新も同じ場所から行えます。

### ドラッグ＆ドロップでインストール

`AutoZWJ.aux2` を AviUtl2 のプレビューウィンドウにドロップすると、AviUtl2 が自動でインストールします。

### 手動でインストール

`AutoZWJ.aux2` を AviUtl2 の `Plugin` フォルダに置き、AviUtl2 を起動します。

## 使い方

1. テンプレートに使うオブジェクトをタイムラインで選び、右クリックして **「[AutoZWJ] インポート設定...」** を開きます。タイムラインが空の場合は、先に素材を置くか、プロジェクトファイルをドロップしてください。
2. プロジェクトをまだ読み込んでいなければ、**「プロジェクトインポート」** が開きます。AviUtl2 に `.rpp`、`.mid`、`.ust`、`.ustx` のいずれかをドロップするか、**「最近のREAPERファイルを選択...」** から選ぶか、**「参照...」** から開きます。トラック一覧を確認し、**「インポート実行」** をクリックします。
3. 設定画面で生成するトラックを選び、パラメータを調整して **「OK」** または **「適用」** をクリックします。

[使い方と機能の詳細](index.md)

## ビルド

MinGW-w64（g++ 15.2 以降）と CMake 3.20 以降が必要です。AviUtl2 SDK は Git サブモジュールで、Dear ImGui のソースは `src/thirdparty/imgui` に同梱しています。クローン後、リポジトリのルートで以下のコマンドを実行します。

```powershell
git submodule update --init
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -G "MinGW Makefiles"
cmake --build build
```

ビルドすると `build/AutoZWJ.aux2` が生成されます。`v*` タグをプッシュすると、GitHub Actions が Release ビルドを行い、GitHub Releases に公開します。[ビルドガイド](build.md)

## 参考

- [AviUtl2 / AviUtl ExEdit2 Plugin SDK](https://spring-fragrance.mints.ne.jp/aviutl/)
- [Dear ImGui](https://github.com/ocornut/imgui)
- [RPPtoEXO ver2.0](https://github.com/Garech-mas/RPPtoEXO-ver2.0)
- [OtomadHelper](https://github.com/otomad/OtomadHelper)
- [om_midi](https://github.com/otomad/om_midi)
- [import_midi_tempos.aux2](https://github.com/sevenc-nanashi/import_midi_tempos.aux2)
- [UltraPaste](https://github.com/zzzzzz9125/UltraPaste)

## コントリビューション

バグ修正や機能追加、ドキュメントの修正、翻訳などを歓迎します。

1. リポジトリをフォークし、作業用ブランチを作ります。
2. 変更をコミットする前に、関連するビルドとテストを実行します。
3. Pull Request に変更内容、その理由、確認方法を記載してください。

大きな機能追加や設計変更は、実装前に Issue でご相談ください。

<p align="center">
  <a href="https://github.com/TNOTawa/AutoZWJ/graphs/contributors">
    <img src="https://contrib.rocks/image?repo=tnotawa/autozwj" alt="コントリビューター">
  </a>
</p>

## Issueの報告

不具合や機能の要望は、まず [Issues](https://github.com/TNOTawa/AutoZWJ/issues) で同じ内容の投稿があるか確認してください。不具合を新しく報告する際は、分かる範囲で以下の情報を添えてください。

- AutoZWJ、AviUtl2、Windows のバージョン
- 使用したファイル形式（RPP、MIDI、UST、USTX、LRC）と再現手順
- 期待した動作と実際に起きたこと
- 関連するログやスクリーンショット。必要であれば、個人情報などを取り除いた最小限のサンプルファイル

## 寄付

AutoZWJ が役に立ったら、以下のサービスから開発を支援できます。

<p align="center">
  <a href="https://ifdian.net/a/tnotawa">
    <img src="https://img.shields.io/badge/Afdian-Sponsor-946CE6?style=flat-square" alt="Afdianで支援">
  </a>
  <a href="https://tnot.fanbox.cc/">
    <img src="https://img.shields.io/badge/pixivFANBOX-Sponsor-0096FA?style=flat-square" alt="pixivFANBOXで支援">
  </a>
</p>

## ライセンス

MIT License
