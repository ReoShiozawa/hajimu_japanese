// Publicly specified ECMAScript semantics used as an independent reference.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, writeFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const root=dirname(dirname(fileURLToPath(import.meta.url)));
const tmp=mkdtempSync(join(tmpdir(),"hajimu-search-profile-"));
const prog=['取り込む '+JSON.stringify(join(root,"hajimu_japanese.hjp"))+' として P'];
const expected=[];
const eq=(expr,expectedValue)=>{
    prog.push('print('+expr+')');
    expected.push(expectedValue);
};
function norm(s,profile){
    // Deliberately implement the Unicode sequence and token joining directly.
    const codepoints=Array.from(s.normalize("NFKC").toLowerCase(), c=>{
        const cp=c.codePointAt(0);
        return cp>=0x30a1&&cp<=0x30f6?String.fromCodePoint(cp-0x60):c;
    });
    if(profile==="title-v1") return codepoints.join("").trim();
    const words=[];
    let word="";
    for(const c of codepoints){
        if(/\s/u.test(c)||"・／/＿_–—-".includes(c)){
            if(word){words.push(word);word="";}
        }else word+=c;
    }
    if(word) words.push(word);
    return words.join(" ");
}
const pieces=["漢字","ｶﾞｲﾄﾞ","カ\u3099","ＡＢＣ","①","😀が","㍿","e\u0301",
    " 式　 ","／曲面","長さ_幅","CAD・設計","a  b","Straße","👩‍🔬","A\u200B B",
    "ABC\uFEFF", "MiXeD", "ΣΣΟΣ", "İ","𠮷󠄀","🇯🇵","＿／—–‐−-","\t　\r\n", ""];
const samples=[...pieces];
let seed=2829;
const rnd=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed;};
for(let i=0;i<256;i++) samples.push(Array.from({length:1+rnd()%7},()=>pieces[rnd()%pieces.length]).join(""));
for(const profile of ["title-v1","tokens-v1"]){
    for(let i=0;i<samples.length;i++){
        const source=samples[i],query=pieces[i%pieces.length],p=JSON.stringify(profile);
        eq('P["search_compat_normalize"]('+JSON.stringify(source)+','+p+')=='+JSON.stringify(norm(source,profile)),"真");
        const text=norm(source,profile);
        const match=norm(query,profile).split(/\s+/u).filter(Boolean).every(term=>text.includes(term));
        eq('P["search_compat_terms"]('+JSON.stringify(source)+','+JSON.stringify(query)+','+p+')',match?"真":"偽");
    }
}
// A hand-specified source map deliberately includes expanding characters,
// combined voiced Kana, collapsed delimiter runs, and astral graphemes.
const mapCases = [
    ["tokens-v1",[["　",""],["😀","😀"],["Ａ","a"],["・＿　"," "],["ｶﾞ","が"],["㍿","株式会社"],[" ",""]]],
    ["title-v1",[[" ",""],["👩‍🔬","👩‍🔬"],["İ","i\u0307"],["か\u3099","が"],["e\u0301","é"],[" "," "],[" "," "],["🇯🇵","🇯🇵"]]],
];
for(const [profile,chunks] of mapCases){
    const source=chunks.map(([text])=>text).join("");
    const key=chunks.map(([,k])=>k).join("");
    const segmenter=new Intl.Segmenter("ja",{granularity:"grapheme"});
    const parts=[...segmenter.segment(source)];
    const edges=[...parts.map(s=>s.index),source.length], owners=[];
    let offset=0;
    for(const [text,k] of chunks){
        const begin=edges.indexOf(offset);
        offset+=text.length;
        const end=edges.indexOf(offset);
        assert(begin>=0 && end>=begin);
        for(let i=0;i<k.length;i++) owners.push([begin,end]);
    }
    for(let start=0;start<=key.length;start++){
        for(let end=start;end<=key.length;end++){
            const call='P["search_compat_range"]('+JSON.stringify(source)+','+JSON.stringify(profile)+','+start+','+end+')';
            const split=i=>i<key.length && key.charCodeAt(i)>=0xdc00 && key.charCodeAt(i)<=0xdfff;
            if(split(start)||split(end)){eq('is_null('+call+')',"真");continue;}
            let g0=owners[start]?.[0]??parts.length, g1=start===end?g0:owners[end-1][1];
            // Only source-grapheme boundaries are allowed; extract the exact original bytes.
            assert.equal(source.slice(edges[g0],edges[g1]),parts.slice(g0,g1).map(s=>s.segment).join(""));
            eq(call,'['+[g0,g1,edges[g0],edges[g1]].join(', ')+']');
        }
    }
}
eq('P["search_compat_range"]("😀㍿", "title-v1",4,6)',"[1, 2, 2, 3]");
eq('P["search_compat_range"]("😀Ａ・＿B", "tokens-v1",3,4)',"[2, 4, 3, 5]");
eq('P["search_compat_range"](" 👩‍🔬 ", "title-v1",2,3)',"[1, 2, 1, 6]");
eq('P["search_compat_range"]("İ", "title-v1",1,2)',"[0, 1, 0, 1]");
eq('P["search_compat_range"]("A  B", "title-v1",1,2)',"[1, 2, 1, 2]");
eq('P["search_compat_range"]("A  B", "tokens-v1",1,2)',"[1, 3, 1, 3]");
eq('is_null(P["search_compat_range"]("😀", "title-v1",1,2))',"真");
eq('is_null(P["search_compat_normalize"]("a","unknown"))',"真");
eq('is_null(P["search_compat_terms"]("text",'+JSON.stringify("term ".repeat(65))+',"tokens-v1"))',"真");
writeFileSync(join(tmp,"invalid.bin"),Buffer.from([0xC3,0x28]));
eq('is_null(P["search_compat_normalize"](読み込む('+JSON.stringify(join(tmp,"invalid.bin"))+'),"title-v1"))',"真");
eq('is_null(P["search_compat_range"](読み込む('+JSON.stringify(join(tmp,"invalid.bin"))+'),"tokens-v1",0,1))',"真");
eq('is_null(P["search_compat_terms"]("text",'+JSON.stringify("a".repeat(4097))+',"tokens-v1"))',"真");
eq('P["search_normalize"]("Straße")',"strasse");
eq('P["search_compat_normalize"]("Straße","title-v1")',"straße");
try{
    const script=join(tmp,"profiles.jp");
    writeFileSync(script,prog.join("\n")+"\n");
    const output=spawnSync(resolve(process.argv[2]),[script],{encoding:"utf8",timeout:30000});
    assert.equal(output.status,0,output.stderr);
    const actual=output.stdout.trimEnd().split(/\r?\n/);
    for(let i=0;i<expected.length;i++) assert.equal(actual[i],expected[i],prog[i+1]);
    assert.equal(actual.length,expected.length);
    console.log(expected.length+" profile/JS normalization, term matching and source-coordinate checks passed");
}finally{rmSync(tmp,{recursive:true,force:true});}
