"""Test the native plugin through the Hajimu interpreter."""
import pathlib
import os
import shutil
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parents[1]
runtime = pathlib.Path(sys.argv[1]).resolve()


def run(path, expected, cwd=root):
    result = subprocess.run([runtime.as_posix(), path.as_posix()], cwd=cwd, timeout=30,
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
    sandbox = pathlib.Path(tmp)
    shutil.copy2(root / "hajimu_japanese.hjp", sandbox)
    shutil.copy2(root / "examples/advanced.jp", sandbox)
    run(sandbox / "advanced.jp", [
        "東京駅 丸の内口",
        "とうきょうえき まるのうちぐちで集合。",
        "東京駅 丸の内口（とうきょうえき まるのうちぐち）で集合。",
        "<ruby>上野駅<rt>うえのえき</rt></ruby>へ移動します。",
        "[上野駅1, 東京駅 丸の内口２, 東京駅 丸の内口10]",
    ], cwd=sandbox)

    shutil.copy2(root / "examples/workflow.jp", sandbox)
    run(sandbox / "workflow.jp", [
        "3", "2", "ｶﾞｲﾄﾞ　Ａ",
        "[[の, ｶﾞｲﾄﾞ　Ａ, と], [と, ガイド A, 。]]",
        "駅前の<mark>ｶﾞｲﾄﾞ　Ａ</mark>と<mark>ガイド A</mark>。",
        "駅前の案内と案内。",
    ], cwd=sandbox)

    path = sandbox / "search.jp"
    path.write_text('''取り込む "./hajimu_japanese.hjp" として P
var textSource="Aか\u3099𠮷\U000e0100e\u0301ｶﾞ"
var spans=P["search_spans"](textSource,"ガ")
var units=["a","b","c","d","e","末尾"]
assert(units[spans[1][0]]=="e" and units[spans[1][1]]=="末尾","範囲を添字に使えません")
assert(units[P["search_find"](textSource,"ガ")]=="b","位置を添字に使えません")
print(spans)
print(P["search_find"](textSource,"ｶﾞ"))
print(P["search_count"](textSource,"が"))
print(P["search_contexts"](textSource,"ガ",1))
print(P["grapheme_slice"](textSource,spans[0][0],spans[0][1]-spans[0][0]))
print(P["search_highlight"](textSource,"𠮷"))
print(P["search_replace"](textSource,"ガ",""))
print(P["検索範囲"]("ＡＢＣＤ","b"))
print(P["検索範囲"]("xさ\u200bしy","さし"))
print(P["検索範囲"]("ｶﾞｷﾞｸﾞ","ぎ"))
print(P["検索範囲"]("あ　\\t  イ  Ｃ","あ い"))
print(P["検索抜粋"]("前　\\t  後","前 後",0)[0][1]=="前　\\t  後")
print(P["検索強調"]("㍿案内","会社"))
print(P["search_highlight"]("Straße","SS"))
print(P["search_spans"]("aßSS","s"))
print(P["search_replace"]("ＡＡＡＡＡ","aa","X"))
print(P["search_spans"]("あいあいあ","アイア"))
print(P["search_count"]("ababababa","aba"))
print(P["search_highlight"]("<ガイド>&ｶﾞｲﾄﾞ","がいど"))
print(P["search_highlight"]("<&>","&"))
print(P["search_highlight"]("<&>","なし"))
print(P["search_replace"]("<ｶﾞ>","が","$1&が"))
print(P["search_find"]("東京","とうきょう"))
print(P["search_count"]("","a"))
print(P["search_spans"]("  ","a"))
print(P["search_contexts"]("本文","別",2))
print(P["search_replace"]("本文","別","置換"))
print(P["search_find"]("𠮷野","𠮷"))
print(P["search_contexts"]("ｱｲ","あい",256))
print(is_null(P["search_find"]("abc"," ")))
print(is_null(P["search_count"](0,"abc")))
print(is_null(P["search_spans"]("abc","")))
print(is_null(P["search_contexts"]("abc","x",-1)))
print(is_null(P["search_contexts"]("abc","x",257)))
print(is_null(P["search_contexts"]("abc","abc",1.5)))
print(is_null(P["search_replace"]("abc","x",0)))
print(is_null(P["search_highlight"]("abc","\u200b")))
print(P["last_error"]())
print(P["search_count"]("ABC","a"))
print(len(P["error_info"]()))
''', encoding="utf-8")
    run(path, [
        "[[1, 2], [4, 5]]", "1", "2", "[[A, か\u3099, 𠮷\U000e0100], [e\u0301, ｶﾞ, ]]",
        "か\u3099", "Aか\u3099<mark>𠮷\U000e0100</mark>e\u0301ｶﾞ", "A𠮷\U000e0100e\u0301",
        "[[1, 2]]", "[[1, 4]]", "[[1, 2]]", "[[0, 6]]", "真", "<mark>㍿</mark>案内",
        "Stra<mark>ß</mark>e", "[[1, 2], [2, 3], [3, 4]]", "XXＡ", "[[0, 3]]", "2",
        "&lt;<mark>ガイド</mark>&gt;&amp;<mark>ｶﾞｲﾄﾞ</mark>", "&lt;<mark>&amp;</mark>&gt;",
        "&lt;&amp;&gt;", "<$1&が>", "-1", "0", "[]", "[]", "本文", "0", "[[, ｱｲ, ]]",
        "真", "真", "真", "真", "真", "真", "真", "真", "正規化後の検索語が空です", "1", "0",
    ], cwd=sandbox)

    # Make the interpreter read original bytes; Python never repairs the input.
    (sandbox / "invalid.bin").write_bytes(bytes([0xC3, 0x28]))
    path = sandbox / "source_coordinates.jp"
    path.write_text('''取り込む "./hajimu_japanese.hjp" として P
print(P["検索原文座標"]("😀㍿ｶﾞ",4,6))
print(P["search_source_range"]("  ｶﾞ 　Ａ  ",0,1))
print(P["search_source_range"]("  ｶﾞ 　Ａ  ",1,2))
print(P["search_source_range"]("  ｶﾞ 　Ａ  ",3,3))
print(P["search_source_range"]("　 ",0,0))
print(is_null(P["search_source_range"]("𠮷",1,2)))
print(is_null(P["search_source_range"]("ab",1,0)))
print(is_null(P["search_source_range"]("ab",0,3)))
print(is_null(P["search_source_range"]("ab",0.5,1)))
print(is_null(P["search_source_range"](読み込む("invalid.bin"),0,0)))
print(P["last_error"]())
print(P["search_source_range"]("㍿",1,1))
print(len(P["error_info"]()))
''', encoding="utf-8")
    run(path, ["[1, 2, 2, 3]", "[2, 3, 2, 4]", "[3, 5, 4, 6]",
               "[8, 8, 9, 9]", "[2, 2, 2, 2]", "真", "真", "真", "真", "真",
               "UTF-8が不正です", "[0, 0, 0, 0]", "0"], cwd=sandbox)

    path = sandbox / "search_limits.jp"
    path.write_text(f'''取り込む "./hajimu_japanese.hjp" として P
var repeated="{"a"*16385}"
print(P["search_count"](repeated,"a"))
print(is_null(P["search_spans"](repeated,"a")))
print(P["last_error"]())
print(is_null(P["search_contexts"](repeated,"a",0)))
print(is_null(P["search_replace"](repeated,"a","{"b"*256}")))
print(P["last_error"]())
print(is_null(P["search_contexts"]("{"a"*9000}","a",256)))
print(P["last_error"]())
''', encoding="utf-8")
    run(path, [
        "16385", "真", "検索結果は16384件までです", "真", "真", "検索結果が大きすぎます",
        "真", "検索結果が大きすぎます",
    ], cwd=sandbox)

    path = sandbox / "phrases.jp"
    path.write_text('''取り込む "./hajimu_japanese.hjp" として P
var dic=[["東京","とうけい"],["東京駅","えき"],["東京駅 前","まえ"],["東京駅","とうきょうえき"]]
var sample="東京駅 前と東京駅で東京へ"
print(P["phrase_reading"](sample,dic))
print(P["用語分割"](sample,dic))
print(P["phrase_segments"]("東京駅 東京駅",dic))
print(P["用語読み"]("カナ 日本",[]))
print(P["phrase_reading"]("東京駅 東",dic))
print(P["phrase_reading"]("か\u3099𠮷\U000e0100か𠮷",[["か","A"],["𠮷","B"]]))
print(P["phrase_reading"]("か\u3099𠮷\U000e0100",[["か\u3099𠮷\U000e0100","一致"]]))
print(P["phrase_segments"]("無 登録",[]))
print(P["phrase_segments"]("",dic))
print(P["phrase_ruby"]("<A & B>と食べる",[["A & B","<名>"],["食べる","たべる"]]))
print(P["用語ルビ"]("カナ&<>",[]))
print(P["sentences"]("「3.14です。」次です！質問？"))
print(len(P["文分割"]("")))
var lines="前。  次！\\r\\n最後"
var pieces=P["sentences"](lines)
print(len(pieces))
print(pieces[0]+pieces[1]+pieces[2]==lines)
var labels=["かな10","カナ2","かな２","ｶﾅ1"]
print(P["sort_by_reading"](labels,[]))
print(labels)
print(P["読み順整列"](["東京駅","東京駅 前","東京"],dic))
print(P["sort_by_reading"]([],[]))
print(is_null(P["sentences"](1)))
print(is_null(P["phrase_segments"]("東京",["東京"])))
print(is_null(P["phrase_reading"]("東京",[[" ","よみ"]])))
print(is_null(P["phrase_ruby"]("東京",[["東京",1]])))
print(is_null(P["sort_by_reading"](["a",1],[])))
print(is_null(P["sort_by_reading"]([],[["a",""]])))
print(P["last_error"]())
print(is_null(P["sort_by_reading"]("abc",[])))
print(is_null(P["phrase_reading"]("''' + "a"*1025 + '''",[["a","''' + "b"*4096 + '''"]])))
print(P["last_error"]())
print(P["phrase_reading"]("再試行",[]))
print(len(P["error_info"]()))
''', encoding="utf-8")
    run(path, [
        "まえととうきょうえきでとうけいへ",
        "[[東京駅 前, まえ], [と, ], [東京駅, とうきょうえき], [で, ], [東京, とうけい], [へ, ]]",
        "[[東京駅, とうきょうえき], [ , ], [東京駅, とうきょうえき]]",
        "カナ 日本", "とうきょうえき 東", "か\u3099𠮷\U000e0100AB", "一致", "[[無 登録, ]]", "[]",
        "&lt;<ruby>A &amp; B<rt>&lt;名&gt;</rt></ruby>&gt;と<ruby>食べる<rt>たべる</rt></ruby>",
        "カナ&amp;&lt;&gt;", "[「3.14です。」, 次です！, 質問？]", "0", "3", "真",
        "[ｶﾅ1, カナ2, かな２, かな10]", "[かな10, カナ2, かな２, ｶﾅ1]",
        "[東京駅, 東京, 東京駅 前]", "[]", "真", "真", "真", "真", "真", "真", "辞書の空欄です",
        "真", "真", "読みの出力が大きすぎます", "再試行", "0",
    ], cwd=sandbox)

    path = sandbox / "phrase_limits.jp"
    entries = ",".join(['["a","b"]'] * 4096)
    labels = ",".join(['"a"'] * 4097)
    path.write_text(f'''取り込む "./hajimu_japanese.hjp" として P
print(P["phrase_furigana"]("a&",[{entries}]))
print(is_null(P["用語ふりがな"]("a",[{entries},["a","c"]])))
print(P["last_error"]())
print(is_null(P["sort_by_reading"]([{labels}],[])))
print(P["last_error"]())
print(is_null(P["sort_by_reading"](["{"a"*32768}","{"b"*32769}"],[])))
print(P["last_error"]())
print(is_null(P["sentences"]("{"文。"*16385}")))
print(P["last_error"]())
''', encoding="utf-8")
    run(path, [
        "a（b）&", "真", "辞書は4096件までです", "真", "整列は4096件までです",
        "真", "整列する文字列の合計は64KiBまでです", "真", "文は16384件までです",
    ], cwd=sandbox)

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
    path = pathlib.Path(tmp) / "text.jp"
    path.write_text('''取り込む "./hajimu_japanese.hjp" として P
var sample="Aか\u3099𠮷\U000e0100e\u0301ｶﾞ"
print(P["書記素数"](sample))
print(P["grapheme_length"](""))
print(P["grapheme_length"]("Aｶﾞ𠮷"))
print(P["書記素切り出し"](sample,1,2))
print(P["grapheme_slice"](sample,3,2147483647))
print(P["grapheme_slice"](sample,5,1))
print(P["grapheme_slice"](sample,1,0))
print(P["grapheme_slice"]("",0,0))
print(is_null(P["grapheme_length"](1)))
print(is_null(P["grapheme_slice"](sample,-1,2)))
print(is_null(P["grapheme_slice"](sample,0,-1)))
print(is_null(P["grapheme_slice"](sample,0.5,1)))
print(is_null(P["grapheme_slice"](sample,6,0)))
print(P["last_error"]())
var title="　ＡＢＣ　 ｶﾞｲﾄﾞ  ① "
var key=P["検索正規化"](title)
print(key)
print(P["search_normalize"](key)==key)
print(P["search_normalize"]("カ\u3099  ｺｰﾋｰ Straße"))
print(P["search_normalize"]("　 "))
print(P["検索部分一致"](title,"abc がいど"))
print(P["search_contains"](title,"ガイド　１"))
print(P["search_contains"](title,"かいど"))
print(P["search_contains"](title,"abcがいど"))
print(P["search_contains"]("東京","とうきょう"))
print(P["search_contains"]("あいあいあいう","アイアイウ"))
print(P["search_contains"]("𠮷野","𠮷"))
print(P["search_contains"]("短","長い"))
print(P["search_contains"]("","a"))
print(P["search_contains"]("''' + "a"*32768 + '''","''' + "a"*16384 + '''b"))
print(P["grapheme_length"]("a\\r\\nb"))
print(P["search_normalize"]("a\\tb\\r\\nｼ"))
print(is_null(P["search_normalize"]([])))
print(is_null(P["search_contains"](1,"abc")))
print(is_null(P["search_contains"](title,"　 ")))
print(P["エラー"]())
print(P["search_normalize"](sample))
print(P["grapheme_slice"](sample,0,5)==sample)
print(len(P["error_info"]()))
''', encoding="utf-8")
    run(path, [
        "5", "0", "3", "か\u3099𠮷\U000e0100", "e\u0301ｶﾞ", "", "", "",
        "真", "真", "真", "真", "真", "開始位置が書記素数を超えています",
        "abc がいど 1", "真", "が こーひー strasse", "",
        "真", "真", "偽", "偽", "偽", "真", "真", "偽", "偽", "偽", "3", "a b し",
        "真", "真", "真", "正規化後の検索語が空です",
        "aが𠮷éが", "真", "0",
    ])
    if sys.platform != "darwin" or os.environ.get("PORTABLE_READING") == "1":
        path = pathlib.Path(tmp) / "portable.jp"
        path.write_text('''取り込む "./hajimu_japanese.hjp" として P
print(P["reading"]("大学生と大学"))
print(P["辞書読み"]("東京駅まで", [["東京駅","とうきょうえき"],["東京","とうけい"]]))
print(P["reading"]("𠮷野"))
print(P["segments_with"]("𠮷野", [["𠮷野","よしの"]]))
print(P["ruby_with"]("A&B", [["A&B","<名>"]]))
''', encoding="utf-8")
        run(path, ["だいがくせいとだいがく", "とうきょうえきまで", "𠮷野",
                   "[[𠮷野, よしの]]", "<ruby>A&amp;B<rt>&lt;名&gt;</rt></ruby>"])
