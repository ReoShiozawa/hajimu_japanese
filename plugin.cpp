#include "common.hpp"
#if defined(__APPLE__) && !defined(HAJIMU_PORTABLE_READING)
#define USE_CF_READING
#include <CoreFoundation/CoreFoundation.h>
#endif
#include <unicode/brkiter.h>
#include <unicode/bytestream.h>
#include <unicode/coll.h>
#include <unicode/casemap.h>
#include <unicode/edits.h>
#include <unicode/normalizer2.h>
#include <unicode/translit.h>
#include <unicode/uchar.h>
#include <unicode/ucharstriebuilder.h>

using U = icu::UnicodeString;
static string utf8(const U& u){
    string s;
    return u.toUTF8String(s);
}
static U input(const Value& v,int limit=1024*1024){
    check(v.type!=VALUE_STRING || v.string.byte_length<=limit,"入力文字列が長すぎます");
    auto s=str(v);
    auto u=U::fromUTF8(s);
    check(utf8(u)==s,"UTF-8が不正です");
    return u;
}
static U transformText(U u,const string& id){
    static thread_local map<string,unique_ptr<icu::Transliterator>> cache;
    auto& t=cache[id];
    if(!t){
        UErrorCode status=U_ZERO_ERROR;
        t.reset(icu::Transliterator::createInstance(U::fromUTF8(id),UTRANS_FORWARD,status));
        check(t && U_SUCCESS(status),u_errorName(status));
    }
    t->transliterate(u);
    return u;
}
static U widenKana(U u){
    return transformText(u,"[\\uFF61-\\uFF9F] Halfwidth-Fullwidth");
}
static U hira(U u){
    return transformText(widenKana(u),"[^\\u30FC] Katakana-Hiragana; NFC");
}
static unique_ptr<icu::BreakIterator> boundaries(const U& s,bool sentence=false){
    UErrorCode status=U_ZERO_ERROR;
    unique_ptr<icu::BreakIterator> it(sentence?
        icu::BreakIterator::createSentenceInstance(icu::Locale::getJapanese(),status):
        icu::BreakIterator::createCharacterInstance(icu::Locale::getRoot(),status));
    check(it && U_SUCCESS(status),u_errorName(status));
    it->setText(s);
    return it;
}
static Value sentences(int,Args a){
    U s=input(a[0]);
    auto it=boundaries(s,true);
    vector<string> rows;
    int begin=it->first();
    for(int end=it->next();end!=icu::BreakIterator::DONE;end=it->next()){
        check(rows.size()<16384,"文は16384件までです");
        rows.push_back(utf8(s.tempSubStringBetween(begin,end)));
        begin=end;
    }
    auto result=hajimu_array();
    for(const auto& row:rows) hajimu_array_push(&result,textValue(row));
    return result;
}
// 書記素単位で管理する配列の添字にも変換なしで渡せるようにする。
static Value countValue(int n){
    auto out=hajimu_number(n);
    out.is_integer=true;
    return out;
}
static Value graphemes(int n,Args a){
    U s=input(a[0]);
    auto it=boundaries(s);
    int begin=it->first();
    if(n==1){
        int length=0;
        while(it->next()!=icu::BreakIterator::DONE) ++length;
        return countValue(length);
    }
    // 元の表記を保ち、結合文字を含む書記素の境界だけで切る。
    int start=integer(a[1]),count=integer(a[2]);
    for(int i=0;i<start && begin!=icu::BreakIterator::DONE;++i) begin=it->next();
    check(begin!=icu::BreakIterator::DONE,"開始位置が書記素数を超えています");
    int end=begin;
    for(int i=0;i<count && end<s.length();++i) end=it->next();
    return textValue(utf8(s.tempSubStringBetween(begin,end)));
}
static const icu::Normalizer2* searchNormalizer(){
    UErrorCode status=U_ZERO_ERROR;
    auto nfkc=icu::Normalizer2::getNFKCCasefoldInstance(status);
    check(nfkc && U_SUCCESS(status),u_errorName(status));
    return nfkc;
}
template<class Emit> static void searchCharacters(const U& kana,Emit emit){
    // 空白列は語の区切りとして残し、両端だけ取り除く。
    int space=-1;
    bool started=false;
    for(int i=0;i<kana.length();){
        int begin=i;
        auto c=kana.char32At(i);
        i+=U16_LENGTH(c);
        if(u_isUWhiteSpace(c)){
            if(started && space<0) space=begin;
        }else{
            if(space>=0) emit(u' ',space,begin);
            emit(c,begin,i);
            space=-1;
            started=true;
        }
    }
}
static U searchKey(const U& value){
    UErrorCode status=U_ZERO_ERROR;
    U folded,key;
    searchNormalizer()->normalize(value,folded,status);
    check(U_SUCCESS(status),u_errorName(status));
    searchCharacters(hira(folded),[&](UChar32 c,int,int){key.append(c);});
    return key;
}
static Value searchNormalize(int,Args a){return textValue(utf8(searchKey(input(a[0]))));}
static U searchNeedle(const Value& value){
    U needle=searchKey(input(value));
    check(!needle.isEmpty(),"正規化後の検索語が空です");
    return needle;
}
template<class Match> static bool searchMatches(const U& text,const U& needle,Match match){
    if(needle.length()>text.length()) return false;
    // KMP法で一致済みの接頭辞を再利用し、同じ文字の繰り返しでも線形時間で探す。
    vector<int> prefix(needle.length());
    auto advanceMatch=[&](int matched,char16_t c){
        while(matched && needle[matched]!=c) matched=prefix[matched-1];
        return matched+(needle[matched]==c);
    };
    for(int i=1;i<needle.length();++i) prefix[i]=advanceMatch(prefix[i-1],needle[i]);
    int matched=0;
    for(int i=0;i<text.length();++i){
        matched=advanceMatch(matched,text[i]);
        if(matched==needle.length()){
            if(match(i+1-matched,i+1)) return true;
            matched=prefix[matched-1];
        }
    }
    return false;
}
static Value searchContains(int,Args a){
    U needle=searchNeedle(a[1]);
    return hajimu_bool(searchMatches(searchKey(input(a[0])),needle,[](int,int){return true;}));
}
static Value hiragana(int,Args a){return textValue(utf8(hira(input(a[0]))));}
static Value katakana(int,Args a){
    return textValue(utf8(transformText(widenKana(input(a[0])),"Hiragana-Katakana; NFC")));
}
static Value full(int,Args a){return textValue(utf8(transformText(input(a[0]),"Halfwidth-Fullwidth")));}
static Value half(int,Args a){return textValue(utf8(transformText(input(a[0]),"Fullwidth-Halfwidth")));}
static Value roman(int,Args a){
    return textValue(utf8(transformText(widenKana(input(a[0])),"Hiragana-Katakana; Katakana-Latin; NFC")));
}
static Value fromRoman(int,Args a){
    U s=input(a[0]);
    // 語末・子音前のnnは撥音1つ。母音・yの前では後半のnを次の音に残す。
    U normalized;
    auto isN=[](char16_t c){return c=='n' || c=='N';};
    for(int i=0;i<s.length();i++){
        if(isN(s[i]) && i+1<s.length() && isN(s[i+1])){
            normalized.append(u"ん");
            auto next=i+2<s.length()?u_tolower(s[i+2]):0;
            if(next!='a' && next!='i' && next!='u' && next!='e' && next!='o' && next!='y') ++i;
        }else normalized.append(s[i]);
    }
    return textValue(utf8(transformText(normalized,"Latin-Hiragana; NFC")));
}
#ifdef USE_CF_READING
static bool hasHan(const U& s){
    for(int i=0;i<s.length();){
        auto c=s.char32At(i);
        if(u_hasBinaryProperty(c,UCHAR_IDEOGRAPHIC) || c==0x3005) return true;
        i+=U16_LENGTH(c);
    }
    return false;
}
#endif
static string escape(const U& s){
    string out;
    for(char c:utf8(s)){
        if(c=='&') out+="&amp;";
        else if(c=='<') out+="&lt;";
        else if(c=='>') out+="&gt;";
        else out+=c;
    }
    return out;
}
struct Span { int begin,end; };
struct GraphemeSource {
    U source;
    vector<int> edges;
    U slice(int start,int end) const {return source.tempSubStringBetween(edges[start],edges[end]);}
    int size() const {return int(edges.size())-1;}
};
struct SearchCoordinates : GraphemeSource {
    U key;
    // One source-grapheme interval per UTF-16 unit in the normalized search key.
    vector<Span> mapping;

    explicit SearchCoordinates(const Value& text){
        source=input(text);
        auto it=boundaries(source);
        for(int i=it->first();i!=icu::BreakIterator::DONE;i=it->next()) edges.push_back(i);
        // ICUの編集履歴はUTF-8バイト位置。原文の各バイトを所属書記素に対応させる。
        string original=utf8(source),normalized;
        vector<int> owner;
        owner.reserve(original.size());
        for(int i=0;i+1<int(edges.size());++i){
            for(int j=edges[i];j<edges[i+1];){
                auto c=source.char32At(j);
                owner.insert(owner.end(),U8_LENGTH(c),i);
                j+=U16_LENGTH(c);
            }
        }
        UErrorCode status=U_ZERO_ERROR;
        icu::Edits edits;
        icu::StringByteSink<string> sink(&normalized);
        searchNormalizer()->normalizeUTF8(0,original,sink,&edits,status);
        check(U_SUCCESS(status),u_errorName(status));
        auto changes=edits.getFineIterator();
        auto origin=[&](int byte,bool last){
            if(!changes.findDestinationIndex(byte,status) || U_FAILURE(status))
                throw runtime_error("正規化位置を取得できません");
            int offset=changes.hasChange()?(last?changes.oldLength()-1:0):byte-changes.destinationIndex();
            return owner.at(changes.sourceIndex()+offset);
        };
        // 仮名変換で符号単位数が変わっても、書記素ごとに原文の範囲を引き継ぐ。
        U folded=U::fromUTF8(normalized),kana=hira(folded);
        auto before=boundaries(folded),after=boundaries(kana);
        mapping.reserve(kana.length());
        int byte=0;
        for(int pos=before->first(),end; (end=before->next())!=icu::BreakIterator::DONE;pos=end){
            int first=origin(byte,false);
            for(int j=pos;j<end;){
                auto c=folded.char32At(j);
                byte+=U8_LENGTH(c);
                j+=U16_LENGTH(c);
            }
            int next=after->next();
            if(next==icu::BreakIterator::DONE) throw runtime_error("仮名変換の書記素境界が不正です");
            mapping.resize(next,{first,origin(byte-1,true)+1});
        }
        check(int(mapping.size())==kana.length(),"仮名変換の書記素境界が不正です");
        searchCharacters(kana,[&](UChar32 c,int begin,int end){
            // 空白を詰めるときは元の空白列の両端を残す。
            Span span={mapping[begin].begin,mapping[end-1].end};
            for(int j=0;j<U16_LENGTH(c);++j) mapping[key.length()+j]=span;
            key.append(c);
        });
        mapping.resize(key.length());
    }
    // Offsets in JS strings, DOM Range and textarea selection are UTF-16 units.
    // Never return half a grapheme, even for a substring of an expanded ligature.
    Span original(int begin,int end) const {
        if(begin==end){
            int edge=begin<key.length()?mapping[begin].begin:int(edges.size())-1;
            return {edge,edge};
        }
        return {mapping[begin].begin,mapping[end-1].end};
    }
    bool scalarBoundary(int pos) const {
        return pos>=0 && pos<=key.length() &&
               (pos==key.length() || !U16_IS_TRAIL(key[pos]));
    }
};
static Value searchSourceRange(int,Args a){
    SearchCoordinates coordinates(a[0]);
    int begin=integer(a[1]),end=integer(a[2]);
    check(begin<=end && coordinates.scalarBoundary(begin) && coordinates.scalarBoundary(end),
          "検索キーのUTF-16範囲が不正です");
    auto span=coordinates.original(begin,end);
    auto row=hajimu_array();
    for(int value : {span.begin,span.end,coordinates.edges[span.begin],coordinates.edges[span.end]})
        hajimu_array_push(&row,countValue(value));
    return row;
}
#include "compat_search.hpp"

struct SearchResult : GraphemeSource {
    vector<Span> hits;
    SearchResult(const Value& text,const U& needle){
        SearchCoordinates coordinates(text);
        searchMatches(coordinates.key,needle,[&](int begin,int end){
            Span hit=coordinates.original(begin,end);
            if(hits.empty() || hits.back().end<=hit.begin) hits.push_back(hit);
            return false;
        });
        // Large key and mapping buffers need not live while formatting the results.
        source=std::move(coordinates.source);
        edges=std::move(coordinates.edges);
    }
};
enum class Search { Find, Count, Spans, Contexts, Highlight, Replace };
template<Search mode> static Value searchOutput(int,Args a){
    SearchResult r(a[0],searchNeedle(a[1]));
    if constexpr(mode==Search::Find) return countValue(r.hits.empty()?-1:r.hits.front().begin);
    if constexpr(mode==Search::Count) return countValue(int(r.hits.size()));
    if constexpr(mode==Search::Spans || mode==Search::Contexts){
        check(r.hits.size()<=16384,"検索結果は16384件までです");
        vector<tuple<string,string,string>> contexts;
        if constexpr(mode==Search::Contexts){
            int radius=integer(a[2],0,256);
            size_t bytes=0;
            for(auto [begin,end]:r.hits){
                auto left=utf8(r.slice(max(0,begin-radius),begin));
                auto match=utf8(r.slice(begin,end));
                auto right=utf8(r.slice(end,min(r.size(),end+radius)));
                bytes+=left.size()+match.size()+right.size();
                check(bytes<=4*1024*1024,"検索結果が大きすぎます");
                contexts.emplace_back(std::move(left),std::move(match),std::move(right));
            }
        }
        auto result=hajimu_array();
        for(size_t i=0;i<r.hits.size();++i){
            auto row=hajimu_array();
            if constexpr(mode==Search::Spans){
                hajimu_array_push(&row,countValue(r.hits[i].begin));
                hajimu_array_push(&row,countValue(r.hits[i].end));
            }else{
                auto& [left,match,right]=contexts[i];
                hajimu_array_push(&row,textValue(left));
                hajimu_array_push(&row,textValue(match));
                hajimu_array_push(&row,textValue(right));
            }
            hajimu_array_push(&result,row);
        }
        return result;
    }
    string out,replacement;
    if constexpr(mode==Search::Replace) replacement=utf8(input(a[2]));
    auto append=[&](const U& part){out+=mode==Search::Highlight?escape(part):utf8(part);};
    int pos=0;
    for(auto [begin,end]:r.hits){
        append(r.slice(pos,begin));
        if constexpr(mode==Search::Highlight) out+="<mark>"+escape(r.slice(begin,end))+"</mark>";
        else out+=replacement;
        check(out.size()<=4*1024*1024,"検索結果が大きすぎます");
        pos=end;
    }
    append(r.slice(pos,r.size()));
    check(out.size()<=4*1024*1024,"検索結果が大きすぎます");
    return textValue(out);
}
#ifdef USE_CF_READING
template<class T> static auto owned(T p){
    check(p!=nullptr,"日本語解析を初期化できません");
    return unique_ptr<remove_pointer_t<T>,decltype(&CFRelease)>(p,CFRelease);
}
static U transcription(CFStringTokenizerRef tokenizer){
    auto raw=static_cast<CFStringRef>(CFStringTokenizerCopyCurrentTokenAttribute(
        tokenizer,kCFStringTokenizerAttributeLatinTranscription));
    if(!raw) return {};
    auto ref=owned(raw);
    auto n=CFStringGetLength(raw);
    vector<UniChar> chars(n);
    CFStringGetCharacters(raw,CFRangeMake(0,n),chars.data());
    return transformText(U(chars.data(),n),"Latin-Hiragana; NFC");
}

#else
#include "portable_reading.hpp"
#endif
static map<U,U> readDictionary(const Value& rows){
    check(len(rows)<=4096,"辞書は4096件までです");
    map<U,U> dictionary;
    size_t bytes=0;
    for(int i=0;i<len(rows);++i){
        auto& row=at(rows,i);
        check(len(row)==2,"辞書は[[単語,読み],...]です");
        U key=input(at(row,0),4096),value=input(at(row,1),4096);
        bytes+=at(row,0).string.byte_length+at(row,1).string.byte_length;
        check(bytes<=1024*1024,"辞書が大きすぎます");
        check(!U(key).trim().isEmpty() && !U(value).trim().isEmpty(),"辞書の空欄です");
        dictionary[key]=value;
    }
    return dictionary;
}
// 登録語だけを対象にし、OSの単語境界や内蔵の読みに依存しない。
class PhraseBook {
    unique_ptr<icu::UCharsTrie> trie;
    vector<U> readings;
public:
    explicit PhraseBook(const map<U,U>& dictionary){
        if(dictionary.empty()) return;
        UErrorCode status=U_ZERO_ERROR;
        icu::UCharsTrieBuilder builder(status);
        for(const auto& entry:dictionary){
            builder.add(entry.first,int(readings.size()),status);
            readings.push_back(entry.second);
        }
        trie.reset(builder.build(USTRINGTRIE_BUILD_FAST,status));
        check(trie && U_SUCCESS(status),u_errorName(status));
    }
    template<class Emit> void scan(const U& s,Emit emit){
        if(!trie){emit(s,U());return;}
        auto it=boundaries(s);
        vector<int> edge;
        for(int p=it->first();p!=icu::BreakIterator::DONE;p=it->next()) edge.push_back(p);
        int pending=0;
        for(size_t i=0;i+1<edge.size();){
            // 書記素を一つずつ照合し、最後に成立した最長の語を採用する。
            trie->reset();
            size_t end=i;
            int match=-1;
            for(size_t j=i+1;j<edge.size();++j){
                auto r=trie->next(s.getBuffer()+edge[j-1],edge[j]-edge[j-1]);
                if(USTRINGTRIE_HAS_VALUE(r)){end=j;match=trie->getValue();}
                if(!USTRINGTRIE_HAS_NEXT(r)) break;
            }
            if(match<0){++i;continue;}
            if(pending<edge[i]) emit(s.tempSubStringBetween(pending,edge[i]),U());
            emit(s.tempSubStringBetween(edge[i],edge[end]),readings[match]);
            pending=edge[end];
            i=end;
        }
        if(pending<s.length()) emit(s.tempSubString(pending),U());
    }
};
static Value sortByReading(int,Args a){
    int count=len(a[0]);
    check(count<=4096,"整列は4096件までです");
    PhraseBook book(readDictionary(a[1]));
    UErrorCode status=U_ZERO_ERROR;
    unique_ptr<icu::Collator> coll(icu::Collator::createInstance(icu::Locale::getJapanese(),status));
    check(coll && U_SUCCESS(status),u_errorName(status));
    coll->setAttribute(UCOL_NUMERIC_COLLATION,UCOL_ON,status);
    check(U_SUCCESS(status),u_errorName(status));
    struct Item { string original; U key; };
    vector<Item> items;
    size_t bytes=0,expanded=0;
    for(int i=0;i<count;++i){
        U s=input(at(a[0],i),65536);
        bytes+=at(a[0],i).string.byte_length;
        check(bytes<=65536,"整列する文字列の合計は64KiBまでです");
        U reading;
        book.scan(s,[&](const U& word,const U& yomi){
            const U& part=yomi.isEmpty()?word:yomi;
            expanded+=utf8(part).size();
            check(expanded<=4*1024*1024,"読みの出力が大きすぎます");
            reading.append(part);
        });
        items.push_back({utf8(s),searchKey(reading)});
    }
    stable_sort(items.begin(),items.end(),[&](const Item& left,const Item& right){
        auto result=coll->compare(left.key,right.key,status);
        check(U_SUCCESS(status),u_errorName(status));
        return result==UCOL_LESS;
    });
    auto result=hajimu_array();
    for(const auto& item:items) hajimu_array_push(&result,textValue(item.original));
    return result;
}
template<class Emit> static void readingTokens(const U& s,const map<U,U>& dictionary,Emit emit){
    auto token=[&](U word,U yomi){
        // 送り仮名はルビの外に出す。
        int end=word.length();
        while(end>1 && yomi.length()>1 && word[end-1]>=0x3041 && word[end-1]<=0x3096 &&
              word[end-1]==yomi[yomi.length()-1]){
            --end;
            yomi.truncate(yomi.length()-1);
        }
        emit(word.tempSubString(0,end),yomi);
        emit(word.tempSubString(end),{});
    };
#ifdef USE_CF_READING
    auto text=owned(CFStringCreateWithCharacters(nullptr,
        reinterpret_cast<const UniChar*>(s.getBuffer()),s.length()));
    auto locale=owned(CFLocaleCreate(nullptr,CFSTR("ja_JP")));
    auto tok=owned(CFStringTokenizerCreate(nullptr,text.get(),CFRangeMake(0,s.length()),
        CFOptionFlags(kCFStringTokenizerUnitWord)|kCFStringTokenizerAttributeLatinTranscription,locale.get()));
    int pos=0;
    while(CFStringTokenizerAdvanceToNextToken(tok.get())){
        auto range=CFStringTokenizerGetCurrentTokenRange(tok.get());
        check(range.location>=pos && range.location<=s.length() && range.length>0 &&
              range.length<=s.length()-range.location,"解析範囲が不正です");
        emit(s.tempSubStringBetween(pos,range.location),{});
        U word=s.tempSubString(range.location,range.length);
        auto found=dictionary.find(word);
        token(word,found!=dictionary.end()?found->second:(hasHan(word)?transcription(tok.get()):U()));
        pos=range.location+range.length;
    }
    emit(s.tempSubString(pos),{});
#else
    portableTokens(s,dictionary,token);
#endif
}
enum class Mode { Read, Ruby, Parts, Plain };
template<Mode mode,bool phrases=false> static Value annotate(int n,Args a){
    U s=input(a[0],65536);
    map<U,U> dictionary;
    if(n==2) dictionary=readDictionary(a[1]);
    if constexpr(!phrases){
        dictionary.emplace(u"日本",u"にほん");
        dictionary.emplace(u"私",u"わたし");
    }
    string out;
    vector<pair<string,string>> parts;
    size_t partBytes=0;
    auto emit=[&](U word,U pronunciation){
        if(word.isEmpty()) return;
        bool ruby=!pronunciation.isEmpty() && pronunciation!=word;
        if constexpr(mode==Mode::Parts){
            parts.emplace_back(utf8(word),utf8(pronunciation));
            partBytes+=parts.back().first.size()+parts.back().second.size();
        }
        else if constexpr(mode==Mode::Ruby)
            out+=ruby?"<ruby>"+escape(word)+"<rt>"+escape(pronunciation)+"</rt></ruby>":escape(word);
        else if constexpr(mode==Mode::Plain)
            out+=utf8(word)+(ruby?"（"+utf8(pronunciation)+"）":"");
        else out+=utf8(ruby?pronunciation:(phrases?word:hira(word)));
        check(out.size()+partBytes<=4*1024*1024,"読みの出力が大きすぎます");
    };
    if constexpr(phrases) PhraseBook(dictionary).scan(s,emit);
    else readingTokens(s,dictionary,emit);
    if constexpr(mode==Mode::Parts){
        auto result=hajimu_array();
        for(auto& row:parts){
            auto item=hajimu_array();
            hajimu_array_push(&item,textValue(row.first));
            hajimu_array_push(&item,textValue(row.second));
            hajimu_array_push(&result,item);
        }
        return result;
    }
    return textValue(out);
}
template<Mode mode> static Value phrase(int n,Args a){return annotate<mode,true>(n,a);}
PLUGIN("hajimu_japanese",
    API("文分割","sentences",sentences,1),
    API("用語読み","phrase_reading",phrase<Mode::Read>,2),
    API("用語分割","phrase_segments",phrase<Mode::Parts>,2),
    API("用語ふりがな","phrase_furigana",phrase<Mode::Plain>,2),
    API("用語ルビ","phrase_ruby",phrase<Mode::Ruby>,2),
    API("読み順整列","sort_by_reading",sortByReading,2),
    API("書記素数","grapheme_length",graphemes,1),
    API("書記素切り出し","grapheme_slice",graphemes,3),
    API("検索正規化","search_normalize",searchNormalize,1),
    API("検索部分一致","search_contains",searchContains,2),
    API("検索互換正規化","search_compat_normalize",compatNormalize,2),
    API("検索互換全語一致","search_compat_terms",compatTerms,3),
    API("検索互換原文座標","search_compat_range",compatRange,4),
    API("検索原文座標","search_source_range",searchSourceRange,3),
    API("検索位置","search_find",searchOutput<Search::Find>,2),
    API("検索件数","search_count",searchOutput<Search::Count>,2),
    API("検索範囲","search_spans",searchOutput<Search::Spans>,2),
    API("検索抜粋","search_contexts",searchOutput<Search::Contexts>,3),
    API("検索強調","search_highlight",searchOutput<Search::Highlight>,2),
    API("検索置換","search_replace",searchOutput<Search::Replace>,3),
    API("ひらがな","hiragana",hiragana,1),
    API("カタカナ","katakana",katakana,1),
    API("全角","fullwidth",full,1),
    API("半角","halfwidth",half,1),
    API("ローマ字","romaji",roman,1),
    API("ローマ字かな","from_romaji",fromRoman,1),
    API("読み","reading",annotate<Mode::Read>,1),
    API("ふりがな","furigana",annotate<Mode::Plain>,1),
    API("ルビ","ruby",annotate<Mode::Ruby>,1),
    API("辞書読み","reading_with",annotate<Mode::Read>,2),
    API("辞書ルビ","ruby_with",annotate<Mode::Ruby>,2),
    API("辞書ふりがな","furigana_with",annotate<Mode::Plain>,2),
    API("辞書分割","segments_with",annotate<Mode::Parts>,2),
    API("読み分割","segments",annotate<Mode::Parts>,1))
