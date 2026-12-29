"""Test the native plugin through the Hajimu interpreter."""
import pathlib
import os
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parents[1]
runtime = pathlib.Path(sys.argv[1]).resolve()


def run(path, expected):
    result = subprocess.run([runtime.as_posix(), path.as_posix()], cwd=root, timeout=30,
                            capture_output=True, encoding="utf-8")
    actual = result.stdout.splitlines()
    if result.returncode or actual != expected:
        raise AssertionError((actual, expected, result.stderr))
    print(f"{path.name}: {len(expected)} checks passed")


run(root / "examples/quickstart.jp", [
    "がっつ ABC",
    "gakkou shin'you sūpā",
    "がっこう しんよう",
    "とうきょうでにほんごをべんきょうする。",
    "今日（きょう）は学校（がっこう）に行（い）く。",
    "&lt;<ruby>東京<rt>とうきょう</rt></ruby>&gt; &amp; <ruby>食<rt>た</rt></ruby>べる",
    "[[漢字, かんじ]]",
])

with tempfile.TemporaryDirectory(dir=root) as tmp:
    path = pathlib.Path(tmp) / "regression.jp"
    path.write_text('''取り込む "./hajimu_japanese.hjp" として P
print(P["hiragana"]("ヴァイオリン ｶﾞ ABC"))
print(P["hiragana"]("コーヒー ｽｰﾊﾟｰ"))
print(P["katakana"]("すし ぱん ｶﾞ"))
print(P["カタカナ"]("がっこう"))
print(P["全角"]("ABC 123 ｶﾞ"))
print(P["fullwidth"]("!?"))
print(P["半角"]("パピプペポ"))
print(P["halfwidth"]("ＡＢＣ　１２３　ガ"))
print(P["ローマ字"]("まっちゃ"))
print(P["ローマ字かな"]("Konnichiwa"))
print(P["reading"]("私は学生です。"))
print(P["furigana"]("東京  カナ!"))
print(P["ruby"]("<&>"))
print(P["読み分割"]("東京")[0][1])
print(P["辞書読み"]("日本", [["日本","にっぽん"]]))
print(P["reading_with"]("東京", [["東京","とうけい"]]))
print(P["辞書ルビ"]("東京", [["東京","<a>"]]))
print(P["ruby_with"]("東京", []))
print(P["読み"](""))
print(len(P["segments"]("")))
print(P["reading"]("abc  カナ。"))
print(is_null(P["katakana"](0)))
print(P["エラー"]())
print(P["error_info"]()[0])
print(is_null(P["reading_with"]("東京", [["東京"]])))
print(is_null(P["ruby_with"]("東京", "bad")))
print(is_null(P["reading_with"]("東京", [["東京",""]])))
print(P["last_error"]())
print(P["romaji"](""))
print(len(P["エラー情報"]()))
print(P["from_romaji"]("nihonn kannji annai nN konnyaku"))
print(P["reading_with"]("食べ",[["食べ","べ"]]))
var dic=[["日本","にほん"],["日本","にっぽん"]]
print(P["辞書ふりがな"]("日本  東京",dic))
print(P["furigana_with"]("日本",dic))
print(P["segments_with"]("日本  東京",dic))
print(P["辞書分割"]("日本",dic)[0][1])
print(is_null(P["segments_with"]("日本",[["日本","   "]])))
print(is_null(P["furigana_with"]("東京",[[1,"とうきょう"]])))
print(is_null(P["segments_with"]("日本",[["日本","''' + "a"*4097 + '''"]])))
print(P["reading"]("日本"))
''', encoding="utf-8")
    run(path, [
        "ゔぁいおりん が ABC",
        "こーひー すーぱー",
        "スシ パン ガ",
        "ガッコウ",
        "ＡＢＣ　１２３　ガ",
        "！？",
        "ﾊﾟﾋﾟﾌﾟﾍﾟﾎﾟ",
        "ABC 123 ｶﾞ",
        "matcha",
        "こんにちわ",
        "わたしはがくせいです。",
        "東京（とうきょう）  カナ!",
        "&lt;&amp;&gt;",
        "とうきょう",
        "にっぽん",
        "とうけい",
        "<ruby>東京<rt>&lt;a&gt;</rt></ruby>",
        "<ruby>東京<rt>とうきょう</rt></ruby>",
        "",
        "0",
        "abc  かな。",
        "真",
        "文字列が必要です",
        "hajimu_japanese",
        "真",
        "真",
        "真",
        "辞書の空欄です",
        "",
        "0",
        "にほん かんじ あんない ん こんにゃく",
        "べ", "日本（にっぽん）  東京（とうきょう）", "日本（にっぽん）",
        "[[日本, にっぽん], [  , ], [東京, とうきょう]]", "にっぽん",
        "真", "真", "真", "にほん",
    ])
    if sys.platform != "darwin" or os.environ.get("PORTABLE_READING") == "1":
        path.write_text('''取り込む "./hajimu_japanese.hjp" として P
print(P["reading"]("大学生と大学"))
print(P["辞書読み"]("東京駅まで", [["東京駅","とうきょうえき"],["東京","とうけい"]]))
print(P["reading"]("𠮷野"))
print(P["segments_with"]("𠮷野", [["𠮷野","よしの"]]))
print(P["ruby_with"]("A&B", [["A&B","<名>"]]))
''', encoding="utf-8")
        run(path, ["だいがくせいとだいがく", "とうきょうえきまで", "𠮷野",
                   "[[𠮷野, よしの]]", "<ruby>A&amp;B<rt>&lt;名&gt;</rt></ruby>"])
