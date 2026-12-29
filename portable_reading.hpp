#pragma once

// 自作の基本語彙。語幹に続く仮名はそのまま保持する。
static const map<U,U>& basicReadings(){
    static const map<U,U> words={
        {u"東京",u"とうきょう"},{u"大阪",u"おおさか"},{u"京都",u"きょうと"},
        {u"北海道",u"ほっかいどう"},{u"札幌",u"さっぽろ"},{u"仙台",u"せんだい"},
        {u"横浜",u"よこはま"},{u"名古屋",u"なごや"},{u"神戸",u"こうべ"},
        {u"広島",u"ひろしま"},{u"福岡",u"ふくおか"},{u"沖縄",u"おきなわ"},
        {u"都",u"と"},{u"県",u"けん"},{u"市",u"し"},{u"駅",u"えき"},
        {u"電車",u"でんしゃ"},{u"新幹線",u"しんかんせん"},{u"自転車",u"じてんしゃ"},
        {u"空港",u"くうこう"},{u"旅行",u"りょこう"},{u"世界",u"せかい"},
        {u"外国",u"がいこく"},{u"中国",u"ちゅうごく"},{u"韓国",u"かんこく"},
        {u"語",u"ご"},{u"英語",u"えいご"},{u"国語",u"こくご"},
        {u"漢字",u"かんじ"},{u"仮名",u"かな"},{u"文字",u"もじ"},
        {u"文章",u"ぶんしょう"},{u"言葉",u"ことば"},{u"言語",u"げんご"},
        {u"読み方",u"よみかた"},{u"辞書",u"じしょ"},{u"変換",u"へんかん"},
        {u"名前",u"なまえ"},{u"意味",u"いみ"},{u"勉強",u"べんきょう"},
        {u"学校",u"がっこう"},{u"小学校",u"しょうがっこう"},{u"中学校",u"ちゅうがっこう"},
        {u"高校",u"こうこう"},{u"大学",u"だいがく"},{u"大学生",u"だいがくせい"},
        {u"学生",u"がくせい"},{u"先生",u"せんせい"},{u"生徒",u"せいと"},
        {u"授業",u"じゅぎょう"},{u"宿題",u"しゅくだい"},{u"試験",u"しけん"},
        {u"問題",u"もんだい"},{u"質問",u"しつもん"},{u"図書館",u"としょかん"},
        {u"数学",u"すうがく"},{u"科学",u"かがく"},{u"研究",u"けんきゅう"},
        {u"情報",u"じょうほう"},{u"学習",u"がくしゅう"},{u"機械",u"きかい"},
        {u"人工知能",u"じんこうちのう"},{u"開発",u"かいはつ"},{u"計算",u"けいさん"},
        {u"会社",u"かいしゃ"},{u"仕事",u"しごと"},{u"電話",u"でんわ"},
        {u"新聞",u"しんぶん"},{u"写真",u"しゃしん"},{u"音楽",u"おんがく"},
        {u"映画",u"えいが"},{u"本",u"ほん"},{u"友達",u"ともだち"},
        {u"家族",u"かぞく"},{u"子供",u"こども"},{u"大人",u"おとな"},
        {u"父",u"ちち"},{u"母",u"はは"},{u"彼女",u"かのじょ"},{u"彼",u"かれ"},
        {u"今日",u"きょう"},{u"昨日",u"きのう"},{u"明日",u"あした"},
        {u"明後日",u"あさって"},{u"毎日",u"まいにち"},{u"今年",u"ことし"},
        {u"去年",u"きょねん"},{u"来年",u"らいねん"},{u"時間",u"じかん"},
        {u"午前",u"ごぜん"},{u"午後",u"ごご"},{u"今",u"いま"},
        {u"朝",u"あさ"},{u"昼",u"ひる"},{u"夜",u"よる"},
        {u"月曜日",u"げつようび"},{u"火曜日",u"かようび"},{u"水曜日",u"すいようび"},
        {u"木曜日",u"もくようび"},{u"金曜日",u"きんようび"},{u"土曜日",u"どようび"},
        {u"日曜日",u"にちようび"},{u"天気",u"てんき"},{u"晴",u"は"},
        {u"雨",u"あめ"},{u"雪",u"ゆき"},{u"空",u"そら"},{u"海",u"うみ"},
        {u"山",u"やま"},{u"川",u"かわ"},{u"花",u"はな"},{u"桜",u"さくら"},
        {u"水",u"みず"},{u"料理",u"りょうり"},{u"寿司",u"すし"},{u"飯",u"はん"},
        {u"食事",u"しょくじ"},{u"美味",u"おい"},{u"茶",u"ちゃ"},
        {u"食",u"た"},{u"飲",u"の"},{u"行",u"い"},{u"帰",u"かえ"},
        {u"見",u"み"},{u"聞",u"き"},{u"読",u"よ"},{u"書",u"か"},
        {u"話",u"はな"},{u"学",u"まな"},{u"教",u"おし"},{u"使",u"つか"},
        {u"買",u"か"},{u"歩",u"ある"},{u"走",u"はし"},{u"住",u"す"},
        {u"好",u"す"},{u"楽",u"たの"},{u"美",u"うつく"},{u"新",u"あたら"},
        {u"難",u"むずか"},{u"優",u"やさ"},{u"大切",u"たいせつ"}
    };
    return words;
}

// 最長一致。未登録部分はまとめて返し、UTF-16のサロゲート対を分割しない。
template<class Emit> static void portableTokens(const U& s,const map<U,U>& custom,Emit emit){
    struct Entry { const U* word; const U* reading; };
    map<char16_t,vector<Entry>> index;
    for(const auto* dict:{&custom,&basicReadings()})
        for(auto& item:*dict) index[item.first[0]].push_back({&item.first,&item.second});
    for(auto& group:index)
        stable_sort(group.second.begin(),group.second.end(),[](Entry a,Entry b){
            return a.word->length()>b.word->length();
        });
    int pos=0,start=0;
    while(pos<s.length()){
        auto group=index.find(s[pos]);
        const Entry* match=nullptr;
        if(group!=index.end()){
            for(auto& entry:group->second){
                if(s.compare(pos,entry.word->length(),*entry.word)==0){
                    match=&entry;
                    break;
                }
            }
        }
        if(!match){
            pos+=U16_LENGTH(s.char32At(pos));
            continue;
        }
        emit(s.tempSubStringBetween(start,pos),U());
        emit(*match->word,*match->reading);
        pos+=match->word->length();
        start=pos;
    }
    emit(s.tempSubString(start),U());
}
