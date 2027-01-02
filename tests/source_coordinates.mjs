// Optional independent JavaScript consumer: validate native offsets by actually
// applying String.slice and Intl.Segmenter to the unmodified source string.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, writeFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const root = dirname(dirname(fileURLToPath(import.meta.url)));
const exe = resolve(process.argv[2]);
const tmp = mkdtempSync(join(tmpdir(), "hajimu-coordinates-"));
const program = ['取り込む ' + JSON.stringify(join(root, "hajimu_japanese.hjp")) + ' として P'];
const expected = [];
const segmenter = new Intl.Segmenter("ja", { granularity: "grapheme" });

// Each item supplies independently specified source/normalized chunks. The
// middle whitespace run occupies several original graphemes but only one key unit.
const cases = [
  [["　", ""], ["Ａ", "a"], [" 　\t", " "], ["ｶﾞ", "が"], ["𠮷󠄀", "𠮷"], [" ", ""]],
  [["👩‍🔬", "👩🔬"], ["㍿", "株式会社"], ["e\u0301", "é"], ["ß", "ss"], ["🇯🇵", "🇯🇵"]],
  [["は\u309A", "ぱ"], ["🙂", "🙂"], ["\u200B", ""], ["①", "1"], ["ﬃ", "ffi"]],
  [["", ""]], [["　\t ", ""]],
];
for (const chunks of cases) {
  const source = chunks.map(([text]) => text).join("");
  const key = chunks.map(([, norm]) => norm).join("");
  const segments = [...segmenter.segment(source)];
  const edges = [...segments.map(s => s.index), source.length];
  const owners = [];
  let sourceOffset = 0;
  for (const [text, norm] of chunks) {
    const begin = edges.indexOf(sourceOffset);
    sourceOffset += text.length;
    const end = edges.indexOf(sourceOffset);
    assert(begin >= 0 && end >= begin, "invalid fixture boundary");
    for (let i = 0; i < norm.length; ++i) owners.push([begin, end]);
  }
  program.push('print(P["search_normalize"](' + JSON.stringify(source) + ')==' + JSON.stringify(key) + ')');
  expected.push("真");
  for (let start = 0; start <= key.length; ++start) {
    for (let end = start; end <= key.length; ++end) {
      const call = 'P["search_source_range"](' + JSON.stringify(source) + ',' + start + ',' + end + ')';
      const splitsPair = i => i < key.length && key.charCodeAt(i) >= 0xDC00 && key.charCodeAt(i) <= 0xDFFF;
      if (splitsPair(start) || splitsPair(end)) {
        program.push('print(is_null(' + call + '))'); expected.push("真");
      } else {
        const g0 = owners[start]?.[0] ?? segments.length;
        const g1 = end === start ? g0 : owners[end - 1][1];
        assert.equal(source.slice(edges[g0], edges[g1]), segments.slice(g0, g1).map(s => s.segment).join(""));
        program.push('print(' + call + ')');
        expected.push('[' + [g0,g1,edges[g0],edges[g1]].join(', ') + ']');
      }
    }
  }
}
try {
  const script = join(tmp, "parity.jp");
  writeFileSync(script, program.join("\n") + "\n");
  const result = spawnSync(exe, [script], {encoding:"utf8", timeout:30_000});
  assert.equal(result.status, 0, result.stderr);
  assert.deepEqual(result.stdout.trimEnd().split(/\r?\n/), expected);
  console.log(expected.length + " JS coordinate/normalization checks passed");
} finally { rmSync(tmp, {recursive:true, force:true}); }
