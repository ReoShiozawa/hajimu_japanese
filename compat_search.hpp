#pragma once

// 既存の検索正規化は変更せず、互換用のプロファイルを明示的に選ぶ。
// ICUのNFKC_Casefoldとは異なり、英字はlowercase、結合子等は保持する。
enum class CompatProfile { TitleV1, TokensV1 };
static CompatProfile compatProfile(const Value& value){
    string name=str(value);
    if(name=="title-v1") return CompatProfile::TitleV1;
    if(name=="tokens-v1") return CompatProfile::TokensV1;
    throw runtime_error("未知の検索プロファイルです");
}
static bool compatSpace(UChar32 c){
    // ECMAScript WhiteSpace + LineTerminator。NELとは区別する。
    return (c>=0x09 && c<=0x0d) || c==0x20 || c==0xa0 || c==0x1680 ||
           (c>=0x2000 && c<=0x200a) || c==0x2028 || c==0x2029 ||
           c==0x202f || c==0x205f || c==0x3000 || c==0xfeff;
}
static bool compatSeparator(UChar32 c){
    switch(c){
        case 0x30fb: case 0xff0f: case 0x2f: case 0xff3f: case 0x5f:
        case 0x2013: case 0x2014: case 0x2d:return true;
        default:return false;
    }
}
static U compatLower(const U& source,icu::Edits *combined=nullptr){
    UErrorCode status=U_ZERO_ERROR;
    auto nfkc=icu::Normalizer2::getNFKCInstance(status);
    check(nfkc && U_SUCCESS(status),u_errorName(status));
    string original=utf8(source),normalized,lower;
    icu::StringByteSink<string> nfkcSink(&normalized),lowerSink(&lower);
    icu::Edits nfkcChanges,lowerChanges;
    nfkc->normalizeUTF8(0,original,nfkcSink,combined?&nfkcChanges:nullptr,status);
    icu::CaseMap::utf8ToLower("",0,normalized,lowerSink,combined?&lowerChanges:nullptr,status);
    if(combined) combined->mergeAndAppend(nfkcChanges,lowerChanges,status);
    check(U_SUCCESS(status),u_errorName(status));
    check(lower.size()<=4u*1024u*1024u,"検索キーが大きすぎます");
    return U::fromUTF8(lower);
}

// 正規化と座標の生成が別々の文字変換規則を持たないようにする。
template<class Emit> static void compatCharacters(const U& lower,CompatProfile profile,Emit emit){
    int first=0,end=lower.length();
    while(first<end && compatSpace(lower.char32At(first))) first+=U16_LENGTH(lower.char32At(first));
    while(end>first){
        int last=lower.moveIndex32(end,-1);
        if(!compatSpace(lower.char32At(last))) break;
        end=last;
    }
    bool started=false;
    int pending=-1;
    for(int i=first;i<end;){
        int begin=i;
        auto c=lower.char32At(i);
        i+=U16_LENGTH(c);
        if(profile==CompatProfile::TokensV1 && (compatSpace(c)||compatSeparator(c))){
            if(started && pending<0) pending=begin;
            continue;
        }
        if(pending>=0){emit(u' ',pending,begin);pending=-1;}
        if(c>=0x30a1 && c<=0x30f6) c-=0x60;
        emit(c,begin,i);
        started=true;
    }
}
static U compatKey(const U& source,CompatProfile profile){
    U key;
    compatCharacters(compatLower(source),profile,[&](UChar32 c,int,int){key.append(c);});
    return key;
}

static Value compatNormalize(int,Args a){
    return textValue(utf8(compatKey(input(a[0]),compatProfile(a[1]))));
}

static Value compatTerms(int,Args a){
    auto profile=compatProfile(a[2]);
    U text=compatKey(input(a[0]),profile);
    U query=compatKey(input(a[1],4096),profile);
    vector<U> terms;
    int start=-1;
    // 各空白区切り語が含まれているか。語順は問わない。順位づけとは別のAPI。
    for(int i=0;i<=query.length();){
        auto c=i==query.length()?UChar32(0x20):query.char32At(i);
        if(compatSpace(c)){
            if(start>=0){
                check(terms.size()<64,"検索語は64語までです");
                terms.push_back(query.tempSubStringBetween(start,i));
                start=-1;
            }
        }else if(start<0) start=i;
        if(i==query.length()) break;
        i+=U16_LENGTH(c);
    }
    for(const auto& term:terms) if(!searchMatches(text,term,[](int,int){return true;})) return hajimu_bool(false);
    return hajimu_bool(true);
}

struct CompatCoordinates : GraphemeSource {
    U key;
    vector<Span> mapping;
    CompatCoordinates(const Value& text,CompatProfile profile){
        source=input(text);
        auto it=boundaries(source);
        for(int i=it->first();i!=icu::BreakIterator::DONE;i=it->next()) edges.push_back(i);
        // ICUが出すNFKC→lowercaseの合成編集履歴を原文UTF-8書記素へ接続。
        vector<int> owner;
        owner.reserve(utf8(source).size());
        for(int i=0;i<size();++i){
            for(int j=edges[i];j<edges[i+1];){
                const auto c=source.char32At(j);
                owner.insert(owner.end(),U8_LENGTH(c),i);
                j+=U16_LENGTH(c);
            }
        }
        icu::Edits changes;
        U lower=compatLower(source,&changes);
        UErrorCode status=U_ZERO_ERROR;
        auto edits=changes.getFineIterator();
        auto origin=[&](int byte,bool last){
            check(edits.findDestinationIndex(byte,status) && U_SUCCESS(status),
                  "正規化位置を取得できません");
            const int offset=edits.hasChange()?(last?edits.oldLength()-1:0):byte-edits.destinationIndex();
            return owner.at(edits.sourceIndex()+offset);
        };
        vector<Span> lowerSpans;
        lowerSpans.reserve(lower.length());
        int byte=0;
        for(int i=0;i<lower.length();){
            auto c=lower.char32At(i);
            int n=U8_LENGTH(c);
            i+=U16_LENGTH(c);
            lowerSpans.resize(i,{origin(byte,false),origin(byte+n-1,true)+1});
            byte+=n;
        }
        compatCharacters(lower,profile,[&](UChar32 c,int begin,int end){
            mapping.insert(mapping.end(),U16_LENGTH(c),
                           {lowerSpans[begin].begin,lowerSpans[end-1].end});
            key.append(c);
        });
    }
    Span original(int begin,int end) const {
        if(begin==end){
            int index=begin<key.length()?mapping[begin].begin:size();
            return {index,index};
        }
        return {mapping[begin].begin,mapping[end-1].end};
    }
    bool scalarBoundary(int i) const {
        return i>=0 && i<=key.length() && (i==key.length()||!U16_IS_TRAIL(key[i]));
    }
};
static Value compatRange(int,Args a){
    CompatCoordinates coordinates(a[0],compatProfile(a[1]));
    int begin=integer(a[2]),end=integer(a[3]);
    check(begin<=end && coordinates.scalarBoundary(begin) && coordinates.scalarBoundary(end),
          "検索キーのUTF-16範囲が不正です");
    auto span=coordinates.original(begin,end);
    auto result=hajimu_array();
    for(int n:{span.begin,span.end,coordinates.edges[span.begin],coordinates.edges[span.end]})
        hajimu_array_push(&result,countValue(n));
    return result;
}
