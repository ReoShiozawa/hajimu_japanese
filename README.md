# hajimu_japanese

## 公式パッケージの導入

v0.1.1 の対象は macOS arm64、Linux x64（Ubuntu 24.04）、Windows x64（MSYS2 UCRT64）です。はじむ v1.6.0 を使用します。
新しいプロジェクトでは最初に `nihongo pkg init` を実行します。

```sh
brew install icu4c@78
nihongo pkg add hajimu_japanese
```

はじむからは `取り込む "hajimu_japanese" として P` で使用できます。
以下のビルド手順はソースから開発する場合のものです。

ICU4C の表記変換と、OS別の読み処理をローカルで使います。

```jp
取り込む "hajimu_japanese" として P
表示(P["ひらがな"]("ｺｰﾋｰ"))
表示(P["ふりがな"]("今日は学校に行く。"))
表示(P["辞書ルビ"]("日本", [["日本","にっぽん"]]))
```

## ビルド依存

- macOS: Homebrew の ICU4C。別の配置なら `make ICU_PREFIX=/path/to/icu`。
- Ubuntu 24.04: `g++ make libicu-dev`。実行時は `libicu74`。
- MSYS2 UCRT64: `make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-icu`。配布時は対応する ICU DLL（icuin、icuuc、icudt）と依存DLLを実行環境の検索パスに置きます。ICUは動的リンクで、ビルド時と同じメジャー版が必要です。
- Python 3 はテスト専用。Windows は `mingw-w64-ucrt-x86_64-python` を使用し、例：`make test HAJIMU=C:/path/hajimu.exe PYTHON=/ucrt64/bin/python3.exe`。

```sh
make
../../../jp/nihongo examples/quickstart.jp
make test HAJIMU=../../../jp/nihongo
```

引数は位置指定。失敗は原則 `null`。直後に `P["エラー"]()` / `last_error()` で理由、`エラー情報()` / `error_info()` で詳細配列を取得できます。次の通常API呼び出しでリセットします。

## API

辞書付き以外は文字列を1つ渡します。

|日本語 / English|結果|
|---|---|
|ひらがな / hiragana|半角・全角カタカナをひらがなに。長音符を維持|
|カタカナ / katakana|ひらがな・半角カナを全角カタカナに|
|全角 / fullwidth|英数、空白、カナなどを全角化|
|半角 / halfwidth|対応する文字を半角化。ガ → ｶﾞ|
|ローマ字 / romaji|かなをラテン文字に。がっこう → gakkou、スーパー → sūpā|
|ローマ字かな / from_romaji|ラテン文字をひらがなに。shin'you → しんよう|
|読み / reading|漢字の推定読みとひらがな化した本文|
|ふりがな / furigana|東京（とうきょう）のような括弧付き本文|
|ルビ / ruby|HTML本文用 ruby / rt。本文と読みの &、<、> をエスケープ|
|読み分割 / segments|[表層, 読み] の配列。ルビ不要部分は読みが空。空白・記号も保持|
|辞書読み / reading_with|(本文, 辞書) → 読みを上書きした本文|
|辞書ルビ / ruby_with|(本文, 辞書) → 読みを上書きしたHTML|
|辞書ふりがな / furigana_with|(本文, 辞書) → 読みを上書きした括弧付き本文|
|辞書分割 / segments_with|(本文, 辞書) → 読みを上書きした [表層, 読み] の配列|

## 読みの扱い

- 例：`P["辞書ふりがな"]("日本", [["日本","にっぽん"]])` → 日本（にっぽん）。分割結果の表層を順につなぐと空白・記号を含む原文になります。
- 表記変換の入力は1MiB、読み解析の本文は64KiB、結果の文字列合計は4MiBまで。辞書は4096件、キー・読み各4096バイト、合計1MiBまで。空白だけの項目は不可。長文は文ごとに分けてください。
- ローマ字入力の nn は語末・子音前で「ん」1つ、母音・yの前は次の音の n を残します。例：nihonn → にほん、annai → あんない。

- macOS は CFStringTokenizer の単語境界とラテン転写を利用し、ユーザー辞書は単語単位の完全一致で適用します。
- Windows・Linux は自作の小規模な基本語彙（portable_reading.hpp）を組み込み、左から最長一致で読みます。追加辞書ファイルは不要です。未登録部分はまとめて保持し、未知の漢字はそのまま残します。文脈・活用を解析しないため、部分一致による誤読やOS間の分割差があります。固有名詞などは例として `P["辞書読み"]("東京駅まで", [["東京駅","とうきょうえき"]])` のように語全体を指定してください。
- 辞書は空でない文字列の組を並べた配列。同一キーは後勝ちで内蔵値より優先します。既定で「日本」は「にほん」、「私」は「わたし」。末尾で一致する送り仮名をルビから外します。HTML出力は属性値用ではありません。
- Macでも `make -B test PORTABLE_READING=1` で辞書版を確認できます。通常版に戻すには `make -B test` で再ビルドしてください。
- ローマ字変換はIMEではなくICUの転写です。往復の完全一致は保証しません。漢字も変換する場合は先に読みを取得します。
