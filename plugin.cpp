#include "common.hpp"
#if defined(__APPLE__) && !defined(HAJIMU_PORTABLE_READING)
#define USE_CF_READING
#include <CoreFoundation/CoreFoundation.h>
#endif
#include <unicode/translit.h>
#include <unicode/uchar.h>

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
enum class Mode { Read, Ruby, Parts, Plain };
template<Mode mode> static Value annotate(int n,Args a){
    U s=input(a[0],65536);
    map<U,U> dictionary={{u"日本",u"にほん"},{u"私",u"わたし"}};
    if(n==2){
        check(len(a[1])<=4096,"辞書は4096件までです");
        size_t bytes=0;
        for(int i=0;i<len(a[1]);++i){
            auto& row=at(a[1],i);
            check(len(row)==2,"辞書は[[単語,読み],...]です");
            U key=input(at(row,0),4096),value=input(at(row,1),4096);
            bytes+=at(row,0).string.byte_length+at(row,1).string.byte_length;
            check(bytes<=1024*1024,"辞書が大きすぎます");
            check(!U(key).trim().isEmpty() && !U(value).trim().isEmpty(),"辞書の空欄です");
            dictionary[key]=value;
        }
    }
#ifdef USE_CF_READING
    auto text=owned(CFStringCreateWithCharacters(nullptr,
        reinterpret_cast<const UniChar*>(s.getBuffer()),s.length()));
    auto locale=owned(CFLocaleCreate(nullptr,CFSTR("ja_JP")));
    auto tok=owned(CFStringTokenizerCreate(nullptr,text.get(),CFRangeMake(0,s.length()),
        CFOptionFlags(kCFStringTokenizerUnitWord)|kCFStringTokenizerAttributeLatinTranscription,locale.get()));
#endif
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
        else out+=utf8(ruby?pronunciation:hira(word));
        check(out.size()+partBytes<=4*1024*1024,"読みの出力が大きすぎます");
    };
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
PLUGIN("hajimu_japanese",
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
