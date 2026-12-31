# Game compatibility

The state of every ShiinaRio game OpenShiina knows the keys of (`Formats.Json`). Update a game's
row when something changes (see [Updating](#updating) at the end).

| Status | Meaning |
|---|---|
| ✅ Plays through | Every route was played or skipped to its end, or every scenario swept to its end (see [Sweeping](#sweeping)) |
| 🟢 Plays | Starts and its routes play, but not all of them were checked |
| 🟡 Starts | Boots to the title screen; the story was not tried yet |
| 🔴 Stops | Stops before the title screen |
| ⚪ Not tried | Not run yet |
| 🔒 No keys | VNDB lists it as a ShiinaRio game; OpenShiina has no keys for its archives yet |

## Games

Every game whose archives OpenShiina can open: the eleven GRAND†CROSS "Plus" games it started
with, and the other ShiinaRio games of GARbro-Mod's scheme database. Their archives open, every
WARC version (1.0 to 1.7; 1.0 and 1.1 need no keys); whether a game plays depends on its engine
version. The interpreter runs engine versions 2.02 to 2.20, 2.30, 2.31 and 2.33 to 2.50; see [engine-notes.md](engine-notes.md), section 1 ("The schemes", "WARC versions") and section 10.
The opcodes and DLL functions of every game's scripts were listed with the C# engine's `ScnTools
opcheck` (branch `legacy-csharp-engine`): none the player does not run is left in the 164 games, 169 releases, that play through, but for Hitozuma
Gui's, Tanetsuke Mura's and Boku Igai's `FE10`, the latter's `FDF2` and Chikan Circle's `FE2E` and `FE2F`, in branches never
taken; all of them play through, as the table below has them. To try a game, `scnboot` (`native/tools/scnboot`)
plays it without a screen and says where it stops, and `tests/sweep.ps1` runs every scenario of it
through ([Sweeping](#sweeping)); [adding-a-game.md](adding-a-game.md) has all the steps.

The notes below name the tools a game was checked with at the time. ScnBoot, `opcheck`,
`routinecheck` and `SCNBOOT_VERIFY_NATIVE` are the C# engine's, on that branch, and a "C# version" of
a routine has since been written again in C++.

- **Release**: the game's first release, or the release the scheme is for (a compilation, a
  "The Motion" edition, a trial, an English version).
- **VNDB**: the game's page, or that release's (`r...`).
- **ShiinaRio**: the engine version START.SCN checks (`03C0`, as RIO.INI's section names it) for
  the games tried; for the others, the version their scheme in GARbro gives, which is not always
  the engine's (Homu☆Plus's scheme says v2.50, its engine is v2.49). Games of one version share
  most of their START.SCN.

The executables each game is recognised by are in `Formats.Json` (`GameMap`). It also has two
schemes that are not one game: "ShiinaRio v2.34 and older" and "ShiinaRio v2.36-2.38", for games
of those versions it does not list.

| Game | Japanese title | Release | VNDB | ShiinaRio | Status | Checked |
|---|---|---|---|---|---|---|
| Hachigatsu no Nostalgia ~The Summer with You~ | 八月のノスタルジア ～the summer with you～ | 2000-07-07 | [v3419](https://vndb.org/v3419) | v2.20 | ✅ Plays through | 2026-11-20 |
| Calendar Girl | カレンダーガール | 2000-07-21 | [v6978](https://vndb.org/v6978) | v2.02 | ✅ Plays through | 2026-11-20 |
| Hana no Kioku 1-2-3 | 花の記憶 わん・つう・すり～ | 2000-11-24 | [r19761](https://vndb.org/r19761) | v2.10 | ✅ Plays through | 2026-11-20 |
| Kanawanu Koi no Monogatari | 叶わぬ恋の物語 | 2001-03-30 | [v20212](https://vndb.org/v20212) | v2.11 | ✅ Plays through | 2026-11-20 |
| Baby, BE -Bedside Emotion- | Baby, BE -Bedside Emotion- | 2001-04-20 | [v1942](https://vndb.org/v1942) | v2.11 | ✅ Plays through | 2026-11-20 |
| Shi-Ka-E-Shi | シ・カ・エ・シ | 2002-01-25 | [v5574](https://vndb.org/v5574) | v2.15 | ✅ Plays through | 2026-11-20 |
| Mahou no Shippo na Dai Ichi wa | 魔法のしっぽな 第一話 | 2002-03-22 | [v14674](https://vndb.org/v14674) | v2.16 | ✅ Plays through | 2026-11-20 |
| Itsuka, Dokoka de ~Ano Amaoto no Kioku~ | いつか、どこかで ～あの雨音の記憶～ | 2002-05-24 | [v3214](https://vndb.org/v3214) | v2.16 | ✅ Plays through | 2026-11-20 |
| Hana no Kioku 7 | 花の記憶 ～第七章～ | 2002-12-20 | [v8713](https://vndb.org/v8713) | v2.18 | ✅ Plays through | 2026-11-20 |
| Mahou no Shippo na Dai San wa | 魔法のしっぽな 第三話 | 2003-01-24 | [v14673](https://vndb.org/v14673) | v2.18 | ✅ Plays through | 2026-11-20 |
| Hana no Kioku 4-5-6 | 花の記憶 よん・ごー・ろく | 2003-02-14 | [r19762](https://vndb.org/r19762) | v2.19 | ✅ Plays through | 2026-11-20 |
| EDEN IV | ＥＤＥＮ４ | 2003-03-28 | [v4601](https://vndb.org/v4601) | v2.20 | ✅ Plays through | 2026-11-19 |
| STAGE | STAGE | 2003-05-02 | [v7271](https://vndb.org/v7271) | v2.20 | ✅ Plays through | 2026-11-20 |
| EDEN V | EDEN V | 2003-07-18 | [v4604](https://vndb.org/v4604) | v2.20 | ✅ Plays through | 2026-11-20 |
| EDEN ~FINAL~ | ＥＤＥＮ～ＦＩＮＡＬ～ | 2004-01-16 | [v2288](https://vndb.org/v2288) | v2.30 | ✅ Plays through | 2026-11-20 |
| Kateinai Choukyou | 家庭内調教 | 2004-01-23 | [v4330](https://vndb.org/v4330) | v2.31 | ✅ Plays through | 2026-11-20 |
| Chain Trap ~Fukushuu no Midara Wana~ | CHAIN TRAP ～復讐の淫罠～ | 2004-04-02 | [v9632](https://vndb.org/v9632) | v2.30 | ✅ Plays through | 2026-11-20 |
| Tekoire Princess! ~Boku ga Mienai Kimi no Tame~ | てこいれぷりんせす！～僕が見えない君のため～ | 2004-09-17 | [v4054](https://vndb.org/v4054) | v2.37 | ✅ Plays through | 2026-11-05 |
| Vanquish | VANQUISH | 2004-10-22 | [v7459](https://vndb.org/v7459) | v2.33 | ✅ Plays through | 2026-11-20 |
| Death☆Meta | です☆めた | 2004-11-26 | [v5707](https://vndb.org/v5707) | v2.33 | ✅ Plays through | 2026-11-20 |
| Hitozuma Onna Kyoushi Reika | 人妻女教師・麗香 | 2004-12-10 | [v3719](https://vndb.org/v3719) | v2.33 | ✅ Plays through | 2026-11-20 |
| Cleavage | CLEAVAGE | 2005-02-18 | [v931](https://vndb.org/v931) | v2.33 | ✅ Plays through | 2026-11-04 |
| Puri-Puri ~PRINCE×PRINCE~ | ぷり・プリ～PRINCE×PRINCE～ | 2005-06-17 | [v3558](https://vndb.org/v3558) | v2.34 | ✅ Plays through | 2026-11-20 |
| Ao no Juuai | 青の獣愛 | 2005-06-24 | [v4048](https://vndb.org/v4048) | v2.34 | ✅ Plays through | 2026-10-13 |
| Ayakashibito | あやかしびと | 2005-06-24 | [v646](https://vndb.org/v646) | v2.34 | ✅ Plays through | 2026-11-20 |
| ONE☆BOKU Faraway so close! | ONE☆BOKU Faraway so close！～お姉ちゃんとボク～ | 2005-08-26 | [v2067](https://vndb.org/v2067) | v2.35 | ✅ Plays through | 2026-11-20 |
| Wana ~Hakudaku Mamire no Houkago~ | 輪罠 ～白濁まみれの放課後～ | 2005-10-21 | [v6680](https://vndb.org/v6680) | v2.36 | ✅ Plays through | 2026-11-20 |
| Gibo to Oba ~Soshite Yuujin no Haha~ | 義母と叔母 ～そして友人の母～ | 2005-12-22 | [v2498](https://vndb.org/v2498) | v2.36 | ✅ Plays through | 2026-11-20 |
| Hitozuma OL -Chijoku no Gyoumu Meirei- | 人妻OL -恥辱の業務命令- | 2005-12-22 | [v2911](https://vndb.org/v2911) | v2.36 | ✅ Plays through | 2026-11-20 |
| Otometeki Koi Kakumei★Love Revo!! | 乙女的恋革命★ラブレボ!! | 2006-01-26 | [v3549](https://vndb.org/v3549) | v2.42 | 🟢 Plays | 2026-11-21 |
| CC Hospital | CCホスピタル | 2006-03-24 | [v5300](https://vndb.org/v5300) | v2.37 | ✅ Plays through | 2026-11-20 |
| Omocha no Sensei Nawa Midori | おもちゃの先生 那波みどり | 2006-03-31 | [v6632](https://vndb.org/v6632) | v2.37 | ✅ Plays through | 2026-11-20 |
| Shinseki no Oba-san | 親戚の小母さん ～離れの熟女、本家の後妻～ | 2006-03-31 | [v4399](https://vndb.org/v4399) | v2.36 | ✅ Plays through | 2026-11-20 |
| Sabae no Ou | 蠅声の王 | 2006-04-28 | [v607](https://vndb.org/v607) | v2.36 | ✅ Plays through | 2026-11-20 |
| Yoyogi Hitozuma Senmon Gakuin ~Nyuuzuma-tachi no Ennui~ | 代々木人妻専門学院～乳妻たちのアンニュイ～ | 2006-06-30 | [v5585](https://vndb.org/v5585) | v2.37 | ✅ Plays through | 2026-11-04 |
| Classmate no Okaa-san | クラスメイトのお母さん | 2006-08-04 | [v5862](https://vndb.org/v5862) | v2.37 | ✅ Plays through | 2026-11-19 |
| Otome Juurin Yuugi | 乙女蹂躙遊戯～Maiden Infringement Play～ | 2006-12-22 | [v4352](https://vndb.org/v4352) | v2.37 | ✅ Plays through | 2026-11-19 |
| Jukubo Gui ~Moto Guradoru no Okaa-san~ | 熟母喰い ～元グラドルのお母さん～ | 2007-01-19 | [v3358](https://vndb.org/v3358) | v2.37 | ✅ Plays through | 2026-11-19 |
| Cleavage [Low Price Edition] | CLEAVAGE 廉価版 | 2007-02-23 | [r1878](https://vndb.org/r1878) | v2.37 | ✅ Plays through | 2026-12-31 |
| Yakata Jukujo ~The Immoral Residence~ | 館熟女 ～The immoral residence～ | 2007-03-23 | [v6109](https://vndb.org/v6109) | v2.37 | ✅ Plays through | 2026-11-20 |
| Houkago no Hoken'i ~Ane Juujoku~ | 放課後の保健医 ～姉・汁辱～ | 2007-03-30 | [v3043](https://vndb.org/v3043) | v2.37 | ✅ Plays through | 2026-11-20 |
| Tentacle Busters | テンタクル☆バスターズ 対未確認生命体交渉係り | 2007-04-27 | [v3795](https://vndb.org/v3795) | v2.38 | ✅ Plays through | 2026-11-19 |
| Draculius | ドラクリウス | 2007-05-25 | [v453](https://vndb.org/v453) | v2.38 | ✅ Plays through | 2026-11-12 |
| Tsukutori | つくとり | 2007-05-25 | [v637](https://vndb.org/v637) | v2.37 | ✅ Plays through | 2026-11-19 |
| Cleavage [Chinese] | 雙峰 CLEAVAGE (Traditional Chinese) | 2007-07-05 | [r7568](https://vndb.org/r7568) | v2.37 | ✅ Plays through | 2026-12-31 |
| Metro Chikansen  ~Kairaku Jousha Annai~ | 牝トロ痴漢線 ～快楽嬢射案内～ | 2007-07-06 | [v5266](https://vndb.org/v5266) | v2.38 | ✅ Plays through | 2026-11-19 |
| Nagagutsu wo Haita Deco | 長靴をはいたデコ | 2007-09-28 | [v606](https://vndb.org/v606) | v2.39 | ✅ Plays through | 2026-11-20 |
| Tsui☆Teru | ツイ☆てる | 2007-11-22 | [v454](https://vndb.org/v454) | v2.40 | ✅ Plays through | 2026-11-19 |
| Helter Skelter | ヘルタースケルター | 2007-11-30 | [v2784](https://vndb.org/v2784) | v2.40 | ✅ Plays through | 2026-11-12 |
| Sis☆Pon ~Haramase♪ Gochisou-sama!~ | シス☆ぽん～孕ませ♪ご馳走さまっ！～ | 2007-11-30 | [v2858](https://vndb.org/v2858) | v2.40 | ✅ Plays through | 2026-11-19 |
| Otome Chibaku Yuugi | 乙女恥曝遊戯～Disgrace Return Play～ | 2007-12-21 | [v4154](https://vndb.org/v4154) | v2.40 | ✅ Plays through | 2026-11-19 |
| Gakuen Pets ~Houkago no Shiikusha~ | 学園ペッツ ～放課後の飼育舎～ | 2007-12-21 | [v5267](https://vndb.org/v5267) | v2.40 | ✅ Plays through | 2026-11-19 |
| Zansho Omimai Moushiagemasu | 残暑お見舞い申し上げます。 | 2008-02-29 | [v625](https://vndb.org/v625) | v2.41 | ✅ Plays through | 2026-11-20 |
| Kichiku Nakadashi Suieibu | 鬼畜中出し水泳部～キャプテン氷川美玲・汁辱～ | 2008-03-14 | [v3968](https://vndb.org/v3968) | v2.41 | ✅ Plays through | 2026-11-19 |
| Stellula Eques ~Shokuzai no Himekishi~ | ステルラエクエス～贖罪の姫騎士～ | 2008-04-25 | [v455](https://vndb.org/v455) | v2.42 | ✅ Plays through | 2026-11-19 |
| Chikan Densha Otoko 2 | 痴漢電車男2 ～伝説へのライナー～ | 2008-05-30 | [v5861](https://vndb.org/v5861) | v2.43 | ✅ Plays through | 2026-11-12 |
| Dokodemo Sukishite Itsudemo Sukishite | どこでもすきしていつでもすきして | 2008-06-27 | [v780](https://vndb.org/v780) | v2.44 | ✅ Plays through | 2026-11-19 |
| Wana II ~Gang Rape~ | 輪罠II ～Gang Rape～ | 2008-06-27 | [v4371](https://vndb.org/v4371) | v2.44 | ✅ Plays through | 2026-11-19 |
| Yokorenbo ~Immoral Mother~ | 横恋母 ～Immoral Mother～ | 2008-07-18 | [v2970](https://vndb.org/v2970) | v2.44 | ✅ Plays through | 2026-11-05 |
| Gakuen Pets 2 ~Pool Side no Shiiku Katsudou~ | 学園ペッツ2 ～プールサイドの飼育活動～ | 2008-10-10 | [v2462](https://vndb.org/v2462) | v2.45 | ✅ Plays through | 2026-11-19 |
| Engage Links | Engage Links | 2008-10-24 | [v1090](https://vndb.org/v1090) | v2.45 | ✅ Plays through | 2026-11-12 |
| Tsuyoimo x Yowaimo | 強妹×弱妹 | 2008-10-24 | [v2185](https://vndb.org/v2185) | v2.45 | ✅ Plays through | 2026-11-12 |
| Chuuchuu Nurse | ちゅうちゅうナース | 2008-10-31 | [v1144](https://vndb.org/v1144) | v2.45 | ✅ Plays through | 2026-10-13 |
| Manin Chijo Densha 2 | 満淫痴女電車2～姉とふたごと人妻と～ | 2008-11-28 | [v5511](https://vndb.org/v5511) | v2.45 | ✅ Plays through | 2026-11-19 |
| Hitozuma Gui ~Manbiki G-man Chijoku Nikki~ | 人妻喰い ～万引きGメン恥辱日記～ | 2008-12-16 | [v2897](https://vndb.org/v2897) | v2.45 | ✅ Plays through | 2026-10-24 |
| Niizuma to Yuukaihan | 新妻と誘拐犯 ～寝取り孕ませ計画～ | 2008-12-19 | [v6456](https://vndb.org/v6456) | v2.45 | ✅ Plays through | 2026-11-19 |
| Reizoku ~Kyonyuu Shimai Choukyou Jugyou~ | 隷属 ～巨乳姉妹調教授業～ | 2009-01-30 | [r13972](https://vndb.org/r13972) | v2.40 | ✅ Plays through | 2026-11-20 |
| Idol Koukai Chijoku Sex | アイドル公開恥辱SEX | 2009-02-13 | [v3063](https://vndb.org/v3063) | v2.46 | ✅ Plays through | 2026-11-20 |
| Mikoko | みここ | 2009-02-27 | [v1363](https://vndb.org/v1363) | v2.46 | ✅ Plays through | 2026-11-20 |
| Douryou no Oku-san ~Netori Tsuma, Netorare Tsuma~ | 同僚の奥さん～ネトリ妻、ネトラレ妻～ | 2009-03-06 | [v2280](https://vndb.org/v2280) | v2.46 | ✅ Plays through | 2026-11-19 |
| Chikan Circle | 痴漢サークル | 2009-05-01 | [v1703](https://vndb.org/v1703) | v2.46 | ✅ Plays through | 2026-11-19 |
| Hana to Otome ni Shukufuku o | 花と乙女に祝福を | 2009-05-29 | [v1545](https://vndb.org/v1545) | v2.46 | ✅ Plays through | 2026-11-05 |
| Stellula Eques Codex | ステルラエクエス コーデックス ～黄昏の姫騎士～ | 2009-05-29 | [v1651](https://vndb.org/v1651) | v2.46 | ✅ Plays through | 2026-11-19 |
| Cruise☆Cruise ~Shoujo no 10nen to Chiisana Yakusoku~ | くる～ず☆クルーズ～少女の10年とちいさな約束～ | 2009-05-29 | [v1780](https://vndb.org/v1780) | v2.46 | ✅ Plays through | 2026-11-20 |
| Shokuinshitsu | 職員室 | 2009-06-26 | [v1696](https://vndb.org/v1696) | v2.46 | ✅ Plays through | 2026-11-12 |
| Chikan Circle 2 | 痴漢サークル2 | 2009-07-03 | [v2102](https://vndb.org/v2102) | v2.47 | ✅ Plays through | 2026-11-12 |
| Chikan Densha Otoko Gaiden | 痴漢電車男外伝 ～伝説へのチェイサー～ | 2009-07-10 | [v1997](https://vndb.org/v1997) | v2.47 | ✅ Plays through | 2026-11-20 |
| Onedari Onapet | おねだりオナペット | 2009-07-31 | [v2213](https://vndb.org/v2213) | v2.47 | ✅ Plays through | 2026-11-19 |
| Chikan Circle 3 | 痴漢サークル3 | 2009-08-21 | [v2424](https://vndb.org/v2424) | v2.47 | ✅ Plays through | 2026-11-19 |
| Mimi o Sumaseba | みみをすませば | 2009-08-28 | [v2208](https://vndb.org/v2208) | v2.47 | ✅ Plays through | 2026-11-19 |
| Gakuen Pets 3 ~Seieki Mamire no Toshokan~ | 学園ペッツ3～精液まみれの図書館～ | 2009-09-11 | [v2564](https://vndb.org/v2564) | v2.47 | ✅ Plays through | 2026-11-19 |
| Mahou Shoujo no Taisetsu na Koto | 魔法少女の大切なこと。 | 2009-09-25 | [v2616](https://vndb.org/v2616) | v2.47 | ✅ Plays through | 2026-11-12 |
| Rin x Sen | RIN×SEN～白濁女教師と野郎ども～ | 2009-09-25 | [v2611](https://vndb.org/v2611) | v2.47 | ✅ Plays through | 2026-11-04 |
| Nakadashi Trilogy | なかだしトリロジー | 2009-10-30 | [r5241](https://vndb.org/r5241) | v2.47 | ✅ Plays through | 2026-11-05 |
| Sadistic Little | サディスティックりとる | 2009-11-06 | [v2850](https://vndb.org/v2850) | v2.47 | ✅ Plays through | 2026-11-05 |
| Last Waltz ~Hakudaku Mamire no Natsu Gasshuku~ | Last Waltz ～白濁まみれの夏合宿～ | 2009-11-27 | [v2864](https://vndb.org/v2864) | v2.47 | ✅ Plays through | 2026-11-04 |
| Imouto Smile | 妹スマイル | 2009-11-27 | [v2847](https://vndb.org/v2847) | v2.47 | ✅ Plays through | 2026-11-05 |
| Niwaka Ane | にわか姉 | 2009-12-11 | [v3005](https://vndb.org/v3005) | v2.47 | ✅ Plays through | 2026-11-19 |
| Hana to Otome ni Shukufuku o Royal Bouquet | 花と乙女に祝福を ロイヤルブーケ | 2010-01-29 | [v3110](https://vndb.org/v3110) | v2.47 | ✅ Plays through | 2026-10-24 |
| Iyashinbo The Motion | 癒しん母 The Motion ～世界で一番好きなひと～ | 2010-02-19 | [r6772](https://vndb.org/r6772) | v2.47 | ✅ Plays through | 2026-10-20 |
| Pure Love! | ぴゅあらっ！ | 2010-02-19 | [v2930](https://vndb.org/v2930) | v2.47 | ✅ Plays through | 2026-10-15 |
| Saimin Seikatsu | 催眠生活 ～校則だから仕方ない！？～ | 2010-02-26 | [v3370](https://vndb.org/v3370) | v2.47 | ✅ Plays through | 2026-10-31 |
| Najimi no Oba-chan | 馴染みのオバちゃん | 2010-03-19 | [v3815](https://vndb.org/v3815) | v2.47 | ✅ Plays through | 2026-11-19 |
| Danchi Wife ~Hitozuma Nude Model no Kenshin~ | 団地ワイフ～人妻ヌードモデルの献身～ | 2010-04-23 | [v3917](https://vndb.org/v3917) | v2.47 | ✅ Plays through | 2026-11-19 |
| Ero-On! | えろおん！ | 2010-04-29 | [v11473](https://vndb.org/v11473) | v2.49 | ✅ Plays through | 2026-10-13 |
| Yume Miru Egoist | 夢みるエゴイスト | 2010-05-14 | [v4045](https://vndb.org/v4045) | v2.47 | ✅ Plays through | 2026-11-19 |
| Oshikake! Entremets | おしかけ！アントルメ | 2010-05-28 | [v3824](https://vndb.org/v3824) | v2.47 | ✅ Plays through | 2026-11-12 |
| You~Gaku | よう∽ガク | 2010-05-28 | [v3810](https://vndb.org/v3810) | v2.47 | ✅ Plays through | 2026-11-19 |
| Can Fes! ~Itazura Majo to Naisho no Gakuensai~ | きゃん☆フェス！～いたずら魔女とナイショの学園祭～ | 2010-06-25 | [v4143](https://vndb.org/v4143) | v2.47 | ✅ Plays through | 2026-10-13 |
| Tenki Ane | 天気姉 | 2010-07-09 | [v4543](https://vndb.org/v4543) | v2.47 | ✅ Plays through | 2026-11-12 |
| Ran→Sem | RAN→SEM～白濁デルモ妻のミイラ捕り～ | 2010-07-23 | [v4645](https://vndb.org/v4645) | v2.47 | ✅ Plays through | 2026-11-04 |
| Vestige -Yaiba ni Nokoru wa Kimi no Omokage- | Vestige ―刃に残るは君の面影― | 2010-07-30 | [v3822](https://vndb.org/v3822) | v2.47 | ✅ Plays through | 2026-11-19 |
| Azu Plus | アズプラス | 2010-08-15 | [v7579](https://vndb.org/v7579) | v2.47 | ✅ Plays through | 2026-10-13 |
| Ryoumaden ~Houkago no Rakuen~ | 凌魔伝 ～放課後の楽園～ | 2010-10-15 | [v5325](https://vndb.org/v5325) | v2.47 | ✅ Plays through | 2026-11-12 |
| Ren'ai Saimin ~Tsun na Kanojo ga dereru Saimin~ | 恋愛催眠～ツンな彼女がデレる催眠～ | 2010-11-26 | [v5108](https://vndb.org/v5108) | v2.47 | ✅ Plays through | 2026-10-31 |
| Saint ~Aa Shu yo | セイント ～あぁ主よ、教え子達に堕とされた私をお許し下さい～ | 2010-12-10 | [v5773](https://vndb.org/v5773) | v2.47 | ✅ Plays through | 2026-11-19 |
| Oreimo Plus | 俺妹プラス | 2010-12-31 | [v6035](https://vndb.org/v6035) | v2.47 | ✅ Plays through | 2026-10-13 |
| Bloody Rondo | BLOODY†RONDO | 2011-01-28 | [v5349](https://vndb.org/v5349) | v2.48 | ✅ Plays through | 2026-11-04 |
| Damatte Watashi no Muko ni Nare! | 黙って私のムコになれ！ | 2011-01-28 | [v5289](https://vndb.org/v5289) | v2.48 | ✅ Plays through | 2026-10-20 |
| Gakushoku no Oba-san The Motion | 学食のおばさん The Motion ～母さんの汁の味～ | 2011-02-25 | [r12508](https://vndb.org/r12508) | v2.48 | ✅ Plays through | 2026-10-22 |
| Tanetsuke Mura | 種憑け村 ～白濁神、念仏講ノ儀～ | 2011-02-25 | [v6353](https://vndb.org/v6353) | v2.48 | ✅ Plays through | 2026-11-04 |
| Sensei! Shite Ageru | 先生っ！ シてあげる | 2011-03-04 | [v6444](https://vndb.org/v6444) | v2.48 | ✅ Plays through | 2026-11-12 |
| Onegan! | おねガン！ | 2011-04-22 | [v6585](https://vndb.org/v6585) | v2.48 | ✅ Plays through | 2026-11-12 |
| Aneiro | アネイロ | 2011-06-24 | [v6590](https://vndb.org/v6590) | v2.49 | ✅ Plays through | 2026-10-13 |
| Homu☆Plus | ほむ☆プラス | 2011-08-14 | [v8019](https://vndb.org/v8019) | v2.49 | ✅ Plays through | 2026-10-13 |
| Doushite Daite Kurenai no!? | どうして抱いてくれないのっ!?～女の子だってヤりたいの！～ | 2011-08-26 | [v6991](https://vndb.org/v6991) | v2.50 | ✅ Plays through | 2026-11-03 |
| Shojo Mama | 処女ママ | 2011-11-04 | [v8077](https://vndb.org/v8077) | v2.49 | ✅ Plays through | 2026-11-04 |
| Yuru Plus | ゆるプラス | 2011-11-25 | [v10125](https://vndb.org/v10125) | v2.49 | ✅ Plays through | 2026-10-13 |
| Sena Plus | 星奈プラス | 2011-12-31 | [v10126](https://vndb.org/v10126) | v2.49 | ✅ Plays through | 2026-10-13 |
| Puchipuchi Idol Kouhosei | ぷちぷちアイドル候補生 ～早くシてよ！マネージャーでしょ～ | 2012-02-24 | [v9973](https://vndb.org/v9973) | v2.49 | ✅ Plays through | 2026-10-15 |
| Shinigami no Testament | 死神のテスタメント ～menuet of epistula～ | 2012-02-24 | [v7650](https://vndb.org/v7650) | v2.49 | ✅ Plays through | 2026-10-24 |
| Kuroneko Plus | 黒猫プラス | 2012-05-18 | [v10586](https://vndb.org/v10586) | v2.49 | ✅ Plays through | 2026-10-13 |
| Intruder | イントルーダー ～侵入者～ | 2012-06-22 | [v10533](https://vndb.org/v10533) | v2.49 | ✅ Plays through | 2026-11-12 |
| Nyaru Plus | ニャルプラス | 2012-08-12 | [v10779](https://vndb.org/v10779) | v2.49 | ✅ Plays through | 2026-10-13 |
| Hin wa Bokura no Fuku no Kami | 貧は僕らの福の神 | 2012-08-24 | [v10042](https://vndb.org/v10042) | v2.49 | ✅ Plays through | 2026-10-20 |
| Boku Igai no Otoko o Shiranai Kanojo | 僕以外の男を知らない彼女が他の男に抱かれていた | 2012-08-31 | [v10816](https://vndb.org/v10816) | v2.49 | ✅ Plays through | 2026-11-04 |
| Son of a ☆ Bitch | サノバ☆ビッチ ～早乙女野薔薇ちゃん、マジ天使!～ | 2012-09-07 | [v11089](https://vndb.org/v11089) | v2.49 | ✅ Plays through | 2026-11-12 |
| Zettai Zetsumei Shoujo | 絶体絶命少女 | 2012-09-28 | [v10217](https://vndb.org/v10217) | v2.49 | ✅ Plays through | 2026-11-12 |
| Toriko no Chigiri | 虜ノ契 ～家族のために身体を差し出す姉と妹～ | 2012-12-14 | [v11603](https://vndb.org/v11603) | v2.49 | ✅ Plays through | 2026-11-19 |
| Rikka Plus | 六花プラス | 2012-12-31 | [v11902](https://vndb.org/v11902) | v2.49 | ✅ Plays through | 2026-10-13 |
| Megane Choukyou ~Megane Shoujo wa Ikan ni Shite Kimoota Kyoushi no Mono ni Natta ka~ | 牝鏡調教 ～メガネ少女は如何にしてキモオタ教師のものになったか～ | 2013-05-24 | [v12626](https://vndb.org/v12626) | v2.49 | ✅ Plays through | 2026-11-19 |
| Gensou no Idea ~Oratorio Phantasm Historia~ | 幻創のイデア～Oratorio Phantasm Historia～ | 2013-06-28 | [v11881](https://vndb.org/v11881) | v2.49 | ✅ Plays through | 2026-10-21 |
| Tojita Sekai no Tori Colony | 閉じたセカイのトリコロニー | 2013-07-26 | [v12473](https://vndb.org/v12473) | v2.49 | ✅ Plays through | 2026-10-24 |
| Love & Piss ~Shoujo no Gaman ga Sekai o Sukuu~ | Love＆Piss ～少女のガマンが世界を救う～ | 2013-08-30 | [v12613](https://vndb.org/v12613) | v2.49 | ✅ Plays through | 2026-11-04 |
| S.D.I.-Sadistic Daughter Incident- ~Musume ni Doutei o Ubawareru Boku~ | S.D.I.-Sadistic Daughter Incident- ～ムスメに童貞を奪われるボク～ | 2013-11-29 | [v13762](https://vndb.org/v13762) | v2.49 | ✅ Plays through | 2026-11-05 |
| Chou Saiminjutsu Gakuen [Trial] | 超催眠術学園 Web体験版 | 2014-05-14 | [r34072](https://vndb.org/r34072) | v2.49 | ✅ Plays through | 2026-11-22 |
| Chou Saiminjutsu Gakuen | 超催眠術学園 | 2014-05-30 | [v14614](https://vndb.org/v14614) | v2.50 | ✅ Plays through | 2026-11-12 |
| Majime to Sasayakareru Ore o Osananajimi no Risa | 真面目と囁かれるオレを幼なじみの理彩が性的な意味も込めて陥落していく話 | 2014-07-18 | [v15537](https://vndb.org/v15537) | v2.49 | ✅ Plays through | 2026-11-19 |
| Majime to Sasayakareru Ore o Jimi Kyonyuu no Nazuna | 真面目と囁かれるオレを地味巨乳のなずなが性的な意味も込めて陥落していく話 | 2014-09-12 | [v16038](https://vndb.org/v16038) | v2.50 | ✅ Plays through | 2026-11-19 |
| Kanojo ga Ore ni Kureta Mono | 彼女が俺にくれたもの。俺が彼女にあげるもの。 | 2014-09-26 | [v14321](https://vndb.org/v14321) | v2.50 | ✅ Plays through | 2026-10-24 |
| Kinpatsu Tarou Monogatari | 金髪太郎物語 | 2014-10-03 | [v16102](https://vndb.org/v16102) | v2.50 | ✅ Plays through | 2026-11-12 |
| Gyaku Katei Kyoushi | 逆家庭教師 ～彼女は僕の先生にして奴隷～ | 2014-12-12 | [v16306](https://vndb.org/v16306) | v2.50 | ✅ Plays through | 2026-10-15 |
| Maki Fes! | マキフェス！ | 2014-12-30 | [v16484](https://vndb.org/v16484) | v2.50 | ✅ Plays through | 2026-10-13 |
| Shuukatsu Katei Kyoushi | シュウカツ家庭教師 | 2015-03-13 | [v16904](https://vndb.org/v16904) | v2.50 | ✅ Plays through | 2026-11-12 |
| Tsugou no Ii Idol | ツゴウノイイアイドル | 2015-04-24 | [v16469](https://vndb.org/v16469) | v2.50 | ✅ Plays through | 2026-10-17 |
| Sorcery Jokers | ソーサリージョーカーズ | 2015-07-24 | [v16337](https://vndb.org/v16337) | v2.50 | ✅ Plays through | 2026-11-05 |
| Gohoushi Nurse ~Mayonaka no Kyousei Call~ | ご奉仕ナース ～真夜中の強精コール～ | 2015-09-18 | [v17971](https://vndb.org/v17971) | v2.50 | ✅ Plays through | 2026-11-04 |
| Kyuuketsuki no Libra | 吸血姫のリブラ | 2015-10-30 | [v17825](https://vndb.org/v17825) | v2.50 | ✅ Plays through | 2026-10-15 |
| Bitch Nee-chan ga Seijun na Hazu ga Nai! | ビッチ姉ちゃんが清純なはずがないっ！ | 2016-04-28 | [v18781](https://vndb.org/v18781) | v2.50 | ✅ Plays through | 2026-10-13 |
| Lovecha ~Tsumasakidachi de, Hitomi o Tojite~ | らぶちゃ ～つま先立ちで、瞳をとじて～ | 2016-04-28 | [v18590](https://vndb.org/v18590) | v2.50 | ✅ Plays through | 2026-11-04 |
| Signalist Stars!! | しぐなリストスタ～ズ!! | 2016-10-28 | [v19590](https://vndb.org/v19590) | v2.50 | ✅ Plays through | 2026-11-12 |
| Bitch Shimai ga Seijun na Hazu ga Nai!! | ビッチ姉妹が清純なはずがないっ！！ | 2017-01-27 | [v20429](https://vndb.org/v20429) | v2.50 | ✅ Plays through | 2026-10-13 |
| Libra of the Vampire Princess | 吸血姫のリブラ (English) | 2017-05-03 | [r44159](https://vndb.org/r44159) | v2.50 | ✅ Plays through | 2026-10-15 |
| Chiccha na Hanayome ~Mada Mada Tsubomi da mon~ | ちっちゃな花嫁 ～まだまだつぼみだもんっ～ | 2017-05-26 | [v20284](https://vndb.org/v20284) | v2.50 | ✅ Plays through | 2026-10-14 |
| Libra of the Vampire Princess: Lycoris & Aoi in "The Promise" PLUS Iris in "Homeworld" | 吸血姫のリブラ (English, fan disc) | 2017-07-07 | [v21459](https://vndb.org/v21459) | v2.50 | ✅ Plays through | 2026-10-20 |
| Oni ga Kuru | 鬼がくる。～姉がひん死でピンチです～ | 2017-09-29 | [v21123](https://vndb.org/v21123) | v2.50 | ✅ Plays through | 2026-11-03 |
| Bitch Gakuen ga Seijun na Hazu ga Nai!!? | ビッチ学園が清純なはずがないっ！！？ | 2017-11-24 | [v21429](https://vndb.org/v21429) | v2.50 | ✅ Plays through | 2026-10-13 |
| Sorcery Jokers [English] | ソーサリージョーカーズ (English) | 2018-01-12 | [r47518](https://vndb.org/r47518) | v2.50 | ✅ Plays through | 2026-10-15 |
| Chuuni Hime no Teikoku | 厨二姫の帝国 | 2018-02-23 | [v17900](https://vndb.org/v17900) | v2.50 | ✅ Plays through | 2026-10-13 |
| Re:Rem Plus | Re:レムプラス | 2018-03-31 | [v22991](https://vndb.org/v22991) | v2.50 | ✅ Plays through | 2026-10-13 |
| Nukige Mitai na Shima ni Sunderu [Trial] | 抜きゲーみたいな島に住んでる貧乳はどうすりゃいいですか? 体験版 | 2018-06-22 | [r57518](https://vndb.org/r57518) | v2.50 | ✅ Plays through | 2026-11-19 |
| Kiki Mimi | ききミミ | 2018-07-26 | [v23506](https://vndb.org/v23506) | v2.50 | ✅ Plays through | 2026-11-19 |
| Nukige Mitai na Shima ni Sunderu | 抜きゲーみたいな島に住んでる貧乳はどうすりゃいいですか? | 2018-07-27 | [v22899](https://vndb.org/v22899) | v2.50 | ✅ Plays through | 2026-11-04 |
| Saimin Paradise! | 催眠ぱらだいす! ～催眠術でツゴウノイイ美少女学園性活～ | 2018-09-28 | [v23063](https://vndb.org/v23063) | v2.50 | ✅ Plays through | 2026-11-12 |
| Nukige Mitai na Shima ni Sunderu... 2 | 抜きゲーみたいな島に住んでる貧乳はどうすりゃいいですか? 2 | 2019-07-26 | [v23741](https://vndb.org/v23741) | v2.50 | ✅ Plays through | 2026-11-05 |
| School Saimin Paradise! ~Sakki made Zenzen Suki Janakatta no ni!?~ | スク～ル催眠ぱらだいす！～さっきまで全然好きじゃなかったのに!?～ | 2019-07-26 | [v25534](https://vndb.org/v25534) | v2.50 | ✅ Plays through | 2026-10-15 |
| Raillore no Ryakudatsusha | レイルロアの略奪者 | 2019-10-25 | [v24752](https://vndb.org/v24752) | v2.50 | ✅ Plays through | 2026-11-21 |
| Sis△Camp | シス△キャン | 2020-10-30 | [v28635](https://vndb.org/v28635) | v2.50 | ✅ Plays through | 2026-10-15 |
| Iyashinbo The Motion [English] | 癒しん母 The Motion (English, fan translation) | 2022 | [r116275](https://vndb.org/r116275) | v2.47 | ✅ Plays through | 2026-11-28 |
| The Pillagers of Raillore | レイルロアの略奪者 (English) | 2025-05-29 | [r84728](https://vndb.org/r84728) | v2.50 | ✅ Plays through | 2026-10-23 |

### No keys yet

The games VNDB lists as ShiinaRio games ([its releases with the engine
"Shiina Rio"](https://vndb.org/r?f=fwShiina_0Rio-), 350 releases of 166 games on 2026-10-13)
that are not in the table above: OpenShiina has no keys for their archives yet (`Formats.Json`),
so they cannot be opened or played until a scheme is found (docs/engine-notes.md, section 1,
"The schemes"). Votes: the people who rated the game on VNDB that day.

Seven games VNDB ties to the engine only through a release of several games are left out: Nakadashi
Hara Maid and Nakadashi Hara Maid 2 (Chain-Reaction; the Nakadashi Trilogy release adds them to its
new Miko Dashi, which is ShiinaRio, but they are KiriKiri games: data.xp3), Hana no Kioku Dai 2, 3,
4 and 6 Shou (Foster; only the remakes Hana no Kioku 1-2-3 and 4-5-6 are ShiinaRio) and Riajuu
Saimin (C:drive.; its own release is KiriKiri, only a later collection with ShiinaRio games names
the engine). Stellula Eques ~Shokuzai no Himekishi~ is tied to it the same way (with Stellula Eques
Codex) and its own releases name no engine, but its files are ShiinaRio's (v2.42): it is in the table above.

10 nin Yaru! ~Soshite Densetsu e~ (10人犯る! ～そして伝説へ～, Circle Lolipop, 2011,
[v9200](https://vndb.org/v9200)) is left out too: VNDB names Shiina Rio for both its releases, but
it is a SAS5 game. Its `lp01.war` starts `war ` (SAS5's archive, as GARbro reads it), not `WARC`,
its pictures are `.iar` and its scenario `.sec5`, and its executable holds no RIO.INI and no
椎名里緒. The `.war` names are the only likeness.

**Ayaka-san to Shuugen-kun & Temptation of Fragrance** (あやかさんとしゅうげんくん＆テンプテーション・オブ・フレグランス,
propeller, 2006-08-31, freeware, [r10317](https://vndb.org/r10317) of Ayakashibito; ayakashiban.exe)
is not a ShiinaRio game, though it shares names with one: its `.war` files are no WARC (a count,
then 0x108-byte entries: a 0x100-byte name, the size, the offset; nothing encrypted), its pictures
are `.lzo` (a compressed BMP), and its two scripts (`t\ab01.SCN`, `t\ab02.SCN`) are a plain list
of 16-bit commands with their strings inline (`0004` a picture, `0008` a transition, `0012` a
wait, `000A` the music), no SCN code of the engine's and no RIO.INI. Only its sounds, `.ogv`, are
ShiinaRio's. Playing it would take a small player of its own (todo.md).

| Game | Japanese title | Release | VNDB | Developer | Votes | Status |
|---|---|---|---|---|---|---|
| Delicious Way |  | 2000-12-29 | [v63587](https://vndb.org/v63587) | Shinonome | 0 | 🔒 No keys |
| Mahou no Shippo na Dai Ni wa | 魔法のしっぽな 第二話 | 2002-09-13 | [v14675](https://vndb.org/v14675) | Sith | 2 | 🔒 No keys |

## Platforms

| Platform | Player | Status | Checked |
|---|---|---|---|
| Windows 10 / 11 (x64) | Avalonia (`OpenShiina.Desktop`; the WPF player of 0.2.0 and before is on the branch `legacy-wpf`) | ✅ The games above | 2026-10-15 |
| Windows on ARM | Avalonia (`OpenShiina.Desktop`) | ⚪ Released; no game run recorded here | |
| Android | Avalonia (`OpenShiina.Android`), Release built with LLVM | 🟢 Plays | 2026-10-08 |
| Linux (x64) | Avalonia (`OpenShiina.Desktop`), on Linux Mint 22.3, X11 | 🟢 Plays: a few games tried | 2026-12-31 |
| macOS (Intel) | Avalonia (`OpenShiina.Desktop`) | 🟡 Starts: games were run, none recorded here to its end | 2026-12-31 |
| macOS (Apple Silicon) | Avalonia (`OpenShiina.Desktop`) | ⚪ Released; no game run recorded here | |
| Nintendo Switch | homebrew (`native/player`) | 🟢 Plays: a few games tried ([switch.md](switch.md)) | |
| iOS | not written yet | ⚪ Planned | |

**Windows** The games were played and checked on Windows 10 (6 cores, RTX 2070, a 240 Hz
screen). At the game's own pace a title screen costs about as much processor as the original
exe (Re:Rem Plus's: about 3% of the machine for both). The GPU mode needs a Vulkan driver.

**Linux** On Linux Mint 22.3 (kernel 7.0, glibc 2.39, X11) every scenario of Azu Plus, Aneiro, Maki
Fes! and Re:Rem Plus runs to its end in scnboot with the lines shown on Windows. In the player: Cleavage
and CC Hospital (their Chinese releases, text in Big5), Raillore with its Vietnamese translation, and
Nukitashi 2's clicks after the window's size changed. Not tried: the GPU mode, Wayland, a controller.

**Android** Checked on a Galaxy S7 (Exynos 8890, Mali-T880, Vulkan 1.0) with Maki Fes!: it
plays, 18.4 frames a second over a session from its perf.log (6.2 before the Release build used
LLVM and the changes of 2026-10-08). Zooms and transitions still drop frames on a phone that old.
Touch controls are described in [player.md](player.md#controls).

## Notes

**Ero-On!** Every route skipped through. It needed `079F` (the window loses its maximise box)
and C# versions of its own zoom routines (START 5E2D6 scaling down, 5DFA5 enlarging: an earlier
build than the other games', engine-notes.md section 10). It is shorter than the others, its
scenario commands are a subset of theirs (34, PRELOAD numbered differently), and the game itself
has no saves: its title offers only start and quit.

**Azu Plus** Needed `03C2` (a checksum of the executable, checked at start), `05C1` and `0516`
(movies drawn straight onto the window). Every route played through.

**Oreimo Plus** The first game. Every route skipped through three times; title, choices, saves,
OPTION page, backlog, movies (MovieMode 0 / 1 and 2).

**Homu☆Plus** Every route skipped through; nothing was added for it.

**Yuru Plus** Every route skipped through; nothing was added for it.

**Sena Plus** Every route skipped through. It was slow (frames over 100 ms) until the v2.49
builds of the hot embedded routines got their C# versions (engine-notes.md, section 10).

**Kuroneko Plus** Every route skipped through; nothing was added for it.

**Nyaru Plus** Every route skipped through; nothing was added for it.

**Rikka Plus** Every route skipped through. It is the only v2.49 game using `0548` (a surface
of a given size), in START's function 207, which plays a movie on its own with MovieMode 0 / 1
and is reached from TOPMENU's `mv\STCODE_T.MPG` and the `MOVIE` command; the scenario never
uses `MOVIE`, so play never reaches it. `0548` was added afterwards (Maki Fes! and Re:Rem Plus
make their pages with it).

**Maki Fes!** Every route skipped through. Its ending movie is a Windows Media file
(`mv\ed.wmv`), played as the MPEG-1 `mv\ed.mpg` the game ships beside it.

**Re:Rem Plus** Every route skipped through. Its zoomed scenes (`$A_CHR` 40 / 41, a 1600 x 900
picture scaled to the screen every frame) took 200 ms a frame until its scaling routine ran as
C# (a third build of scale32; engine-notes.md, section 10).

**Maki Fes! and Re:Rem Plus (engine v2.50)** 1280 x 720, 53 scenario commands, shown through Direct3D. v2.50 has an
opcode table of its own (read from REMPLUS.EXE: Data/ScnOps/ops_v250.tsv) and 1025 picture
slots; they needed the v2.49 opcodes their START uses (ScnVm.Menus.cs) and four of v2.50
(ScnVm.Engine250.cs: zlib-packed blocks for the saves, characters drawn from the scripts' own
pictures); see engine-notes.md, section 10. The window menu the game puts on its window (exit,
window size) is not shown: the players' own window does both.

**Ao no Juuai** (engine v2.34, aoj.EXE) The oldest engine tried: an opcode table of its own
(Data/ScnOps/ops_v234.tsv) and the handlers where v2.34's differ (ScnVm.Engine234.cs); its
settings are in aoj.INI. In ScnBoot it plays its story to frame 30,000 with choices, and it was
played in the Avalonia player; every embedded x86 routine has a C# version. What v2.34 does
otherwise: its menus poll the mouse in a loop that draws nothing, so a task reading `0456` /
`0458` (or the clock, `03BC` / `03BD`) twice in a frame waits for the next; a frame ends where a
task waits, not at the first picture; music has one stream (`06E3` volume, `06EC` fade); a named
operand is named up to its first `}`; its first music file is a RIFF WAVE. It also needed `0A28`,
`0A5C`, `0502`, `0028`, `03A2`-`03A5`, `03AD`, `03BB`-`03BE` and `02EE` / `02EF` fixed for every
version. What is left for other 2.34 games is in docs/todo.md ("Other ShiinaRio games").

**Ayakashibito** (propeller, ayakasi.EXE, engine v2.34, patch 1.03) is the same build of the
engine as Ao no Juuai (aoj.EXE: the same sections and handlers), and its archives (WARC 1.5) open
with the same keys, which no scheme had under its name: it has its own now. Its 2,756 S25 and
22,803 OGV come out whole (SE_1158.OGV is a WAVE of no samples in the archive itself); its
scenarios are 179 SCN. AYA_F.WAR to AYA_L.WAR are MPEG-1 movies under the archives' extension.
opcheck found `0BD0`, strncpy (the speaker's name cut from a message line); its save thumbnail
(START2 12B77, 80 x 60 from blocks of 10 x 10) has its C# version, the same as its x86 code. The
title screen and the start of the story play in ScnBoot; the scenarios were not swept yet.

**Aneiro** (engine v2.49, ver 1.03a) Skipped to the end by the user (2026-10-10). Every embedded
x86 routine has a C# version. It needed `010E` finding the save folder itself, `06E6` (a music
stream's sample rate, for loop points in ms), `02CB` (memcmp) and kernel32 CreateDirectoryA,
MultiByteToWideChar / WideCharToMultiByte. ALcot's updaters find the game by the installer's
registry key (a copied game has none); their files are an FA2 archive in the resource "UPDATE"
(records of 0x118 bytes, packed with GARbro's Fa2 LZ), taken out and copied into the game.

**Bitch Nee-chan ga Seijun na Hazu ga Nai! (ver 1.02), Bitch Shimai ga Seijun na Hazu ga Nai!!
(ver 1.01), Bitch Gakuen ga Seijun na Hazu ga Nai!!? (ver 1.00)** (engine v2.50) In ScnBoot: the
title and the story (Nee-chan and Gakuen to frame 30,000, Shimai with its opening movie to frame
16,000), nothing missing. In the players their menus ran at 1 frame a second until their SSE2
scaling and blur routines got C# versions (2026-10-11); every embedded x86 routine has one now.
Bitch Nee-chan is the game the translations were tried on (README, "Translations"). Nee-chan
needed BITCHES.EXE in GameMap (GARbro's has only BITCHES2/3), a DecodeBin for its scheme (without
it start.scn had garbage at 0x200) and its date at 0x1020, 0x20160409 (worked out from the 16
pictures whose bytes use that slot; the exe's build date breaks their row tables). Its START
wants SSE2 (cpuid says so for a START with that refusal; the interpreter and X86Jit run SSE /
SSE2), `0410`, kernel32 GetVersionExA / LoadLibraryA (HID_ONAHOLE.dll, its USB device, as if
absent), user32 GetMessageExtraInfo, and glyphs clipped to their 28 x 29 frame. Gakuen needed
user32 SetMenuItemInfoW and `009C` read as v2.50 reads it (pixels only after a text other than
0). Two opcodes only these games' START uses were added after the user's crash logs
(2026-10-11): `1072`, the engine's box blur of a picture into another (Shimai's `$EX,PPBLUR`
depth of field: checked in ScnBoot, the background blurred, the character sharp), and `0113`,
whether a file is in a given archive (Gakuen asks its patch archives `BITCHES3_P?.WAR` for a
picture's variant).

**Chuuchuu Nurse** (engine v2.45, CHUCHU.EXE) Its executable's code is encrypted (a `.riox`
stub decrypts it at start), and the game checks its checksum: START stopped with "Program
Revision Error" until `03C2` gave this executable's value. Its 679 opcodes are v2.47's with the
same operands. In ScnBoot: the title, a new game, the story with its pictures, text and music to
frame 9,000. Its save thumbnails (START 70036AF3: 160 x 120 from blocks of 5 x 5 of the 800 x 600
picture; 70036B67 the same code for 400 x 300 from blocks of 2 x 2) ran as translated x86 code
until 2026-10-17: they now take the C# thumbnail (SCNBOOT_VERIFY_NATIVE: the same bytes).

**Chuuni Hime no Teikoku** (engine v2.50, CHU2HIME.EXE, ver 1.01) opcheck: nothing missing.
Two things were added for it (2026-10-13). Its START copies its music (`m\*.ogv`) into a buffer
of its own before `06D6` opens it there, as Bitch Nee-chan's does with Ogg: the length of an OGV
in memory is now read from its header (its third dword + 52), where it stopped at the title.
Its blur (START 9406E) is Bitch Nee-chan's code with its work buffers 8 bytes further on: it ran
on the x86 interpreter, 12 s a call, until its signature was given the C# blur32
(SCNBOOT_VERIFY_NATIVE: the same pictures). Swept: 50 scenarios, every one to its end; its
messages often take two or three lines of a scenario, shown together (60% of the lines counted).

**Chiccha na Hanayome ~Mada Mada Tsubomi da mon~** (engine v2.50, CHIPPANA.EXE) opcheck:
`0460` / `0461`, the pointer shown again / hidden (its START hides it after 3 s without a move).
The first sweep (2026-10-14) found three more faults, fixed. Its scheme's DecodeBin had GARbro's
date (engine-notes.md, "DecodeBin's date"): one dword of st\lis_1Z.s25 came out wrong, and
loading it wrote over the scripts' stack (a process of 4.3 GB, frames of 30 s); its date is
0x20161012, and all 1,669 S25, 225 TXT and 6,360 OGV of its archives now come out whole. Its
story read the scene replay's scenarios of CHIPPANA_E3.WAR, which name voices the game does not
have (`0158` stopped on v\HAR0140.ogv): files are now taken from the archives the scripts
mounted, in their order. Its blur (START 9764A) is Chuuni Hime's code with other offsets: on the
interpreter until its signature was given the C# blur32 (SCNBOOT_VERIFY_NATIVE: the same bytes).
Swept again: 111 scenarios, every one to its end. Five more of its routines, which neither the
start nor the sweep runs (its menus' and saves'), were given C# versions on 2026-10-31 (ScnTools
routines found them alike other games'): START C04AC samples of 26 x 26 (Chuuni Hime's are
25 x 25), B9224 / B9270 blocks of 75 rows of 396 bytes, EFCLIB 2C29 xor dwords and 7766 invert32
(other padding); each the same bytes as its x86 code on 200 random cases (ScnTools routinecheck).

**Kyuuketsuki no Libra** (engine v2.50, LIBRA.EXE, with its patch of the first edition
LIBRA_HP.WAR and its update LIBRA_U1.WAR) opcheck: nothing missing. Its scheme has no DecodeBin,
and none of the 16,033 files of its archives needs one (no entry has the flags of Decrypt2); its
1,241 S25, 106 TXT and 2 OGV all come out whole. Every embedded routine it runs has its C#
version. The first sweep (2026-10-15) stopped in 9 scenarios with "Out of script memory": its
scenes of large event pictures keep up to 964 MB of the scripts' heap (a block of 126 MB among
them), which had 768 MB; it has 1.5 GB now (engine-notes.md section 10). Swept again: 105
scenarios, every one to its end.

**Libra of the Vampire Princess** (the English Kyuuketsuki no Libra on Steam, LIBRAeS.exe of
2023, engine v2.50, with its X-rated patch: LIBRAES_P1-P4.WAR, LIBRAES_D2.WAR) is a release of
its own: another scheme, another build of the engine and other scripts (LIBRAES_S-B.WAR, which
RIO.INI's Arc names; LIBRAES_S.WAR is an older set). Its scheme had no DecodeBin, but 65 of its
files use one (START.SCN among them): the date, 0x20170505, was worked out from its English text
(engine-notes.md, "DecodeBin's date"). opcheck found five opcodes and twelve DLL functions
missing; with them its START takes and gives back most of the address space with VirtualAlloc,
adds its own fonts from its archives (Arbutus Slab, Noto Serif, Redressed, Roboto) and sets them
with the text code `_C`, calls a Steam DLL and the device DLL kept as .WAR files, and saves into
data_libraes\ in the game's folder (all in engine-notes.md, "The 2023 build of v2.50"; the saves
go to the player's own folder). Five embedded routines were new: four small ones given C# of
their own (a copy that doubles some characters, a mark found in a text, a text's width by
tables, a glyph mask of any size; the x86 interpreter learnt `repne scasb` to check them) and
its blur, Chiccha na Hanayome's code with other offsets, given the C# blur32 (30 s a frame on
the interpreter before). Swept: 131 scenarios, every one to its end.

**Sorcery Jokers** (the English release by MangaGamer, SJSe.EXE, engine v2.50, 1920 x 1080) has
its own scheme; its DecodeBin had GARbro's shared date, which spoiled 8 of its pictures: its own,
0x20160725, was worked out from its English text. opcheck found five opcodes and three user32
functions missing (engine-notes.md, "Sorcery Jokers"); its START wants SSE2. Eight embedded
routines were new, all given C# (a blank S25 maker whose rows have no length, a mask and a copy
of a 1920-wide picture, a text width, a scan past double-byte characters, a picture's pointers
made offsets again, a colour saturation through tables after it, and the C# not), checked
against their x86 code. Its first sweep (2026-10-15) found two faults of the player, fixed:
`02C6` (memmove) copied at most 64 MB, so the last 18 MB of its 82 MB EVE21_01D.S25 never
reached its pool and relocating that picture wrote all over the memory (a process of 5 GB, its
scripts overwritten); and its movies are Windows Media only (mv\*.wmv, no MPEG-1 beside them),
which nothing here could play then: such a movie was taken as played to its end (not shown).
They play since (2026-10-15): four WMV3 with WMA 2 sound and the ending in VC-1 Advanced profile
with WMA Pro, decoded here (engine-notes.md, "Windows Media movies"). Each movie frame (1280 x
720) is enlarged to the screen by START 429E0 (3 x 3 pixels from each 2 x 2, MMX): a routine that
calls, so it stayed on the x86 interpreter, 540 ms a frame, until it was given C# (2026-10-17,
2.8 ms; SCNBOOT_VERIFY_NATIVE: 268 frames of the first opening, the same bytes).
Swept again: 101 scenarios, every one to its end.

**Puchipuchi Idol Kouhosei** (桃色劇場, PETITxPETIT.EXE, engine v2.49, 800 x 600; its package's
CloneCD image, MODE2/2352 sectors, all of Form 1) needs no DecodeBin (no entry has the flags of
Decrypt2); its 464 S25, 68 TXT and 1,499 OGV come out whole. opcheck: user32 GetWindowLongA /
SetWindowLongA (its START takes the maximize box off the window's style while a menu of its own
is open, and puts it back), kept here and given back. Every routine it runs has its C# version.
Swept: 66 scenarios, every one to its end.

**Gyaku Katei Kyoushi** (シリカゲル, its download edition, GYAKUKATE.EXE, engine v2.50) needed
nothing new: no DecodeBin (no entry has the flags of Decrypt2; its 161 S25, 53 TXT and 1,182
OGV come out whole), opcheck found nothing missing, and every routine it runs has its C#
version. Swept: 51 scenarios, every one to its end.

**Pure Love!** (しゃくなげ, PURELOVE.EXE, engine v2.47, 800 x 600) had its scheme but no GameMap
entry (its .exe now tells it). opcheck: `0563`, its cross-fade of two 32-bit pictures into a
third (engine-notes.md, "Into the game"). Its embedded routine after the xorstream moves a
rectangle of 32-bit pixels by a fraction of a pixel (2 x 2 weights in sixteenths): C# shift32,
71 calls the same as its x86 code (SCNBOOT_VERIFY_NATIVE). Swept: 172 scenarios, every one to
its end.

**School Saimin Paradise! ~Sakki made Zenzen Suki Janakatta no ni!?~** (Onomatope*Raspberry,
SUKUPARA.EXE, engine v2.50, 1280 x 720) had no keys: its scheme came out of its executable
(engine-notes.md, section 1, "A scheme from the executable"), with DecodeBin's date 0x20190512.
opcheck found nothing missing, and every routine it runs has its C# version. Swept: 46
scenarios, every one to its end.

**Sis△Camp** (Onomatope*Raspberry, its DL edition, SISCAMP_DDL.exe, engine v2.50, 1280 x 720)
had no keys, and its executable is packed: the scheme came out of a memory dump of the running
game (engine-notes.md, section 1, "A scheme from the executable"), with DecodeBin's date
0x20201020. opcheck: kernel32 `FreeLibrary`. Its START loads `plugin.dll`, which is no file
(the executable makes it as it runs: the DL edition's DRM.dll), stops when it does not load,
calls its `executeAPI` once without looking at what it gives, and frees it: the player has it
load. Two embedded routines had no C# version: its subpixel32 (START C1E08) is a build of its
own, whose partly covered right pixel weighs the next source pixel by D4 in every lane and, on
the rows from two source rows, is the average of its 2 x 2 source pixels (609 calls and 392
random cases the same as its x86 code), and its enlarge32 (C375C) is Re: Rem Plus's with other
padding (188 calls the same). Swept: 66 scenarios, every one to its end.

**Tsugou no Ii Idol** (D：drive., TSUGOI.EXE, engine v2.50, 1280 x 720) had its scheme but not
its executable's name, so it was not recognised: `TSUGOI.EXE` is mapped to it now. No entry
needs DecodeBin (none has the flags of Decrypt2); its 289 S25, 81 TXT and 2 OGV come out whole.
opcheck found nothing missing, and every routine it runs has its C# version. Swept: 80
scenarios, every one to its end.

**Hin wa Bokura no Fuku no Kami** (Bonbon Company, BINBO.EXE, engine v2.49, 800 x 600) is the
first game tried with its archives' ExtraCrypt, BinboCrypt (from GARbro): its 1,400 S25, 119 TXT
and 12,499 OGV come out whole. No entry needs DecodeBin (none has the flags of Decrypt2).
opcheck found nothing missing, and every routine it runs has its C# version. Swept: 117
scenarios, every one to its end.

**Libra of the Vampire Princess: Lycoris & Aoi in "The Promise" PLUS Iris in "Homeworld"** (Onomatope*, the English fan disc on Steam, LIBRAeSe.exe, engine v2.50, 1280 x 720)
had no keys. Its executable is laid out as the main game's (and School Saimin Paradise!'s), so
its scheme was read from it (engine-notes.md, section 1, "A scheme from the executable"): the
HelperKey, a ShiinaImage of 46,962 bytes, and as ExtraCrypt a MakiFesCrypt (the code its plug-in
carries after the shared DecodeTable; the main game's is a YuruPlusCrypt) with the seed
0x042034D4. No entry needs DecodeBin (none has the flags of Decrypt2); its 295 S25, 6 TXT and 2
OGV come out whole (LIBRAeSe_S2.WAR is a DLL, as the main game's _S2). opcheck's one opcode,
`000A` at START 9B5DE, is two bytes after a return (`0285`), not code. Its blur (START B90AF) is
the main game's with its work buffers 4 bytes further on: it ran on the x86 interpreter, 10-25 s
a frame, until its signature was given the C# blur32 (16 calls the same as the x86 code). Swept:
5 scenarios, every one to its end.

**Iyashinbo The Motion** (GuiltyPLUS, IYASHIm.EXE, engine v2.47, 800 x 600): its 664 S25, 82 TXT
and 2,284 OGV come out whole; no entry needs DecodeBin. Its save screen asks for a comment in an
edit box, with opcodes no other game here had: `0960` text, x, y, w, h, v makes the box (v its
handle; CreateWindowExA "EDIT" in FUN_00416F20 of v2.47), `097E` takes it away (DestroyWindow),
`07A9` reads its text (GetWindowTextA), `07A8` writes it (SetWindowTextA, which was taken for
the title alone), and user32 `UpdateWindow`. The player has them as controls of its own, but
shows no box yet: the comment stays what the scripts put there. Its "Motion" animations
(a\*.a, 800 x 600) are MPEG-1 video streams alone, no system stream around them and no sound:
they stopped the scenarios that play them (`05C9` failed) until the player took such a stream as
it is. The game is found by its archives' names too, so its executable is not needed. Swept: 82
scenarios, every one to its end.

Its English fan translation (Iyashinbo The Motion [English], [r116275](https://vndb.org/r116275):
the game with IYASHIm_S, \_T and \_D.WAR packed again, the scripts, the text and the menus'
pictures) stopped at once on "Unknown opcode 5059": the tool that packed them leaves the
entries unencrypted and stores their signature (`YPK`) as it is, where the game's own are XORed
with the unpacked size (engine-notes.md, "Packed again"), so START.SCN came out still packed.
The engine reads both, and so does the player now (WarcOpener). All 3,030 files come out whole;
swept on 2026-11-28: 82 scenarios, every one to its end (55.8% of the lines shown, as the
Japanese release's).

**Gakushoku no Oba-san The Motion** (GuiltyPLUS, GAKUOBAm.EXE, engine v2.48, 800 x 600) needed
nothing new: its 812 S25, 68 TXT and 2,548 OGV come out whole, opcheck found nothing missing, and
its two embedded routines (a thumbnail and xorstream) already had their C# versions. Its "Motion"
animations (a\*.a) are MPEG-1 system streams, which played before. Swept: 68 scenarios, every one
to its end.

**The Pillagers of Raillore** (the English Raillore no Ryakudatsusha, RAILLOREe.exe, engine v2.50,
1920 x 1080) had no scheme; its own was read from its executable as the other English releases'
were: the HelperKey after the IEND of its key image, the image's length (45,492) from the routine
that reads it, and its YPK plug-in, a bytecode program that is AltCountCrypt. Its DecodeBin has
its own build date, 0x20210815 (the executable has it too). Its START calls RIOSUB.DLL's colour
changes of a picture (`rsS25ChangeHSL`, `rsS25ColorBalance`, `rsS25ChangeCBHSL`), now in C#
(ScnVm.RioSub.cs, written from the DLL's code and run against it), and its DXGI presentation,
which does not start here (the scripts draw as without it); it asks kernel32 for
`IsWow64Process` through `GetModuleHandleA` / `GetProcAddress`. Its title fades in a loop that
draws, paints and reads the clock (`03BD`) until 500 ms have passed: a task that painted since
it last read the clock in a frame now waits for the next one. Its pool of full-screen pictures
is cut from one VirtualAlloc, whose first picture was freed when its slot got another: such
blocks are never a slot's now. Its new embedded routines were all given C# and checked against
their x86 code (random cases or SCNBOOT_VERIFY_NATIVE): two subpixel32 builds (one does not draw
its bottom row from two source rows), a blur32 and an enlarge32 of other padding, pictures
enlarged two, three and four times and 3:2 into 1920 x 1080, a 750 x 420 thumbnail with its row
copies and its 24 to 32-bit copy, a mask, a text width, and dwords inverted or XORed with a
byte. The x86 interpreter, which those checks run on, has SSE2's double instructions, CMOVcc
and LAHF now. Swept: 130 scenarios, every one to its end.

**Shinigami no Testament** (3rdEye, TESTAMENT.EXE, engine v2.49, 1280 x 720): opcheck found
nothing missing; three embedded routines ran as x86 code until they were given C# (its save
thumbnail, 116 x 65 from blocks of 11 x 11, its rows' copy, and a copy with every byte
inverted), checked against their x86 code. Swept: 75 scenarios, every one to its end.

**Tojita Sekai no Tori Colony** (TinyBell, TRC.EXE, engine v2.49, 1280 x 720) had its scheme but
not its executable's name: `TRC.EXE` is mapped to it now. Its START frees picture slots over
0x100 (`04B1` stopped it): v2.49 takes 0x400 slots now, as v2.50 does. Its text uses `_n`, which
swaps the text record with record n (FUN_004315C0 of v2.47; the record keeps its place in the
text and draws its font again). Four embedded routines were given C#: its save thumbnail (240 x
135 from blocks of 5 x 5), two copies of its rows and Raillore's inversion of dwords with other
padding. Swept: 501 scenarios, every one to its end.

**Kanojo ga Ore ni Kureta Mono** (Onomatope*, MONOMONO.EXE, engine v2.50, 1024 x 768): opcheck
found nothing missing; two embedded routines were given C# (the copy of its save thumbnail's
rows and a 22 x 22 mask from a picture), checked against their x86 code. Swept: 53 scenarios,
every one to its end.

**Hana to Otome ni Shukufuku o Royal Bouquet** (ensemble, HANARB.EXE, engine v2.47) had its
scheme but not its executable's name: `HANARB.EXE` is mapped to it now. START checks its
executable's checksum (`03C2`, as Can Fes! does); it was added. It loops a piece of music that
has no loop point by its length, `06F0` (the stream's length in ms, its PCM bytes * 1000 / its
bytes a second). Its text uses `_n` too. Two embedded routines were given C#: its enlarge16, the
known one but for its weights and the first byte of each pixel it mixes made FF, and a stream
of dwords XORed with a key that changes after each. Swept: 44 scenarios, every one to its end.

**Hitozuma Gui ~Manbiki G-man Chijoku Nikki~** (Guilty, hitoz.exe, engine v2.45) had its scheme
but not its executable's name: `hitoz.exe` is mapped to it now. Its START sets the most tasks
(`000A`), reads timeGetTime (`03B6`), sets a timer up before a movie (`0320`, `0321`) and paces
its frames with `07BF` (a wait that input ends early); `0028`, the wait of its menus, is every
version's now. It opens its system save as DataPath + "\hit_sys.bin": the double backslash made
the path's last part a UNC root, no name with a '.', so it was taken for the save folder, which
`010E` says is there and `0154` could not open. Its START declares the local "{ret_flag}": the
declarations (`03CE`, `03CF`) read their names to the 0, where other names stop at a '}' (the
two readers of a memory dump of the game are those of v2.47). Its two embedded routines had
their C# versions. opcheck finds one opcode, `FE10`, in a branch of CONFIG.SCN taken when an
entry of a table there is 2 (none is in the file): neither its engine nor v2.47 has a handler
for it, so the game would stop there as the player does. Swept: 141 scenarios, every one to its
end.

**Damatte Watashi no Muko ni Nare!** (ensemble, DAMAMUKO.EXE, engine v2.48, 800 x 600) had its
scheme but not its executable's name: `DAMAMUKO.EXE` is mapped to it now. Its RIO.INI says v2.48,
the scheme v2.47; it runs with v2.49's opcodes, opcheck finding nothing missing. Its 1,913 S25,
173 TXT and 11,769 OGV come out whole; no entry needs DecodeBin (the shared one its scheme names
is never used). Every routine it runs has its C# version. Swept: 163 scenarios, every one to its
end.

**Gensou no Idea ~Oratorio Phantasm Historia~** (3rdEye, IDEA.EXE, engine v2.49, 1280 x 720, with
its update IDEA_U1.WAR) had its scheme but not its executable's name: `IDEA.EXE` is mapped to it
now. Its 1,986 S25, 75 TXT and 14,246 OGV come out whole; no entry needs DecodeBin. Its TOPMENU
uses `008C` and `008D`, which v2.49 has otherwise than v2.47: they copy the current text record
aside and back (Sena Plus 0x43AC20 / 0x43AC40, one place for every record), around a label drawn
with the record; that part of the menus is not reached by the sweep. Three embedded routines ran
as translated x86 code until they were given C#: its subpixel32 (START A4724) is Re: Rem Plus's
v2.50 build with other padding (393 calls the same as its x86 code), a thumbnail (A3F6F, 192 x 108
from blocks of 6 x 6 of the 1280 x 720 picture) and a copy of dwords XORed with a byte (F5440;
its one call the same). Swept: 70 scenarios, every one to its end.

**Can Fes! ~Itazura Majo to Naisho no Gakuensai~** (engine v2.47, CANFES.EXE) START checks
itself three ways before its title. `03C2` gives this executable's checksum (it wants
v ^ 306723180 = -1948973168). kernel32 `GetModuleFileNameA` names the executable, which START
reads whole (737,280 bytes) and compares with `ogv.ogv` of CANFES_D.WAR, a copy of it: the
player gives the .exe's name in the game folder (GameMap). `00DF` unmounts that archive. Then
`0A30` looks for its DVD: a drive holding `canfes.bin` of 1,744,830,464 bytes (without it the
original asks for the disc again and again). START reads nothing from the disc (every
file is installed): the player looks in the machine's CD / DVD drives (Windows), and without the
disc answers for it, a drive of its own whose canfes.bin is the size START then compares it with
(read from START itself; no disc image or table needed). `0A31` then names that drive as an extra
folder, where nothing is looked for. In ScnBoot: the warning, the opening movie,
the title, a new game and the story's first scenes with their pictures, text and music to frame
21,500. Its embedded x86 routines all run as C#: scale32 (START 73A40) is a build of its own
whose first column of a row adds its last source pixel when it should not (written out in
ScnVm.Scale32.cs; 505 random cases the same as its x86 code; SCNBOOT_VERIFY_NATIVE=1 to frame
13,231 found no call that differs), and its thumbnail (68 x 51 from blocks of 11 x 11), the
thumbnail's copy into a picture and the rule fade without inversion are the known routines with
other numbers. opcheck: nothing missing.

**Saimin Seikatsu ~Kousoku dakara Shikatanai!?~** (C:drive., SAIMIN.EXE, engine v2.47, 800 x 600)
had its scheme and executable's name. START checks its executable's checksum (`03C2`, as Can
Fes! does) and stopped with "Program Revision Error": its value was added. Its archives' 1,854
S25, 181 TXT and 13,352 OGV come out whole (its `OGV.OGV` is a copy of its executable, not a
sound). Five embedded routines ran as translated x86 code or on the interpreter until they had
C#: its thumbnail (76 x 56 from blocks of 10 x 10), builds of shift32 and blend32 with loops of
their own (the same bytes), and its zoom and pan, builds of Ero-On!'s scale16 and enlarge16
(the same bytes); each checked against its x86 code (SCNBOOT_VERIFY_NATIVE) in the scenarios
that call it. Swept: 181 scenarios, every one to
its end.

**Ren'ai Saimin ~Tsun na Kanojo ga Dereru Saimin~** (C:drive., RENSAI.EXE, engine v2.47, 800 x
600) had its scheme and executable's name. Its 2,142 S25, 215 TXT and 12,600 OGV come out whole
(`OGV.OGV`: its executable again). Its save thumbnail (84 x 63 from blocks of 9 x 9) ran as
translated x86 code until it had C#, checked against its x86 code. Swept: 215 scenarios, every
one to its end.

**Oni ga Kuru** (Enishi Soft, ONIKURU.EXE, engine v2.50, with RIOSUB.DLL) had its scheme and
executable's name; its 13,247 S25, TXT and Ogg files come out whole with GARbro's DecodeBin date
(0x20170428). Tried with tests/newgame.ps1 (2026-11-03, the first game so). It needed two DLL
functions: shlwapi `PathStripPathA` (its START keeps a file's name of a path; every scenario
stopped on it) and RIOSUB `rsDialogViewText` (a menu shows a text file in a dialog: the host's
message box shows it). Its routines all run as C#: one new (D14F0, every full-width space 81 40
of a text made 87 40) and five builds of known ones with other numbers (24 to 32 bits for
238 x 133, a 45 x 45 mask of a picture 1600 wide, saturation with its tables 5 bytes nearer,
xor32 with other padding), each the same bytes as its x86 code on 200 random cases (ScnTools
routinecheck). Swept: 80 scenarios, every one to its end.

**Doushite Daite Kurenai no!?** (chococo, DODAKURE.EXE, engine v2.50, 800 x 600) had its scheme and
executable's name; its 14,127 files come out whole (no entry uses Decrypt2). DODAKURE_A.WAR and
_Z.WAR are MPEG movies under an archive's name, played by name. Its START checks its executable:
`03C2` gives this one's checksum (it wants v ^ 306723180 = -1421357033). Its save thumbnail (232 x
174 from blocks of 3 x 3, then copied and made 32-bit) ran as translated x86 code until it had C#
(three routines, each the same bytes as its x86 code on 200 random cases). The sweep's grid of
clicks hit a button of its message window (at 75% across, 72% down) and missed its choices (30-45%
down): sweep.ps1 now runs a stuck scenario again with other clicks. Swept: 237 scenarios, every
one to its end.

The games of 2026-11-04 were tried one after another with tests/newgame.ps1; what each needed:

**Rin x Sen** (Guilty+, RINxSEN.exe, engine v2.47 with RINxSEN.INI), **Last Waltz ~Hakudaku
Mamire no Natsu Gasshuku~** (Guilty, WALTZ.exe, v2.47) and **Ran→Sem** (Guilty+, its download
edition, RANDL_.exe, v2.47) had their schemes and executables' names (Rin x Sen's added the day
before); their 3,964, 7,176 and 3,970 files come out whole. Their START, as every Guilty game's
tried since (Tanetsuke Mura, and Material's Boku Igai below), sets an engine flag from RIO.INI's
MouseLR_Change with `049D` (and reads it with `049C`), which the player did not do. Ran→Sem's
routines ran as translated x86 code until they had C#: its xor32 and enlarge16 (Ero-On!'s with
other padding), and its save thumbnail (100 x 75 from blocks of 8 x 8, the rows written 2,400 bytes
apart), each the same bytes as its x86 code on random cases. Swept: 188, 130 and 169 scenarios,
every one to its end; their lines shown are fewer than their lines, as Hitozuma Gui's: a message
of two or three lines, and the speaker's name before it, show at once.

**Tanetsuke Mura** (Guilty, tane.exe, engine v2.48 with tane.ini) had its scheme and executable's
name; START's `049D` was all it lacked. Its two add-on scenarios (ADD\TANE_00A.WAR and on, which
START looks for and mounts by their path) each load a copy protection DLL of their own before
they mount the rest; the player does not answer for it, and plays the game without them (START
finds none: only the archives of the game folder are opened). `FE10` is in its menus' branches
for a state they do not know, as in Hitozuma Gui. Swept: 380 scenarios, every one to its end
(messages of several lines).

**Bloody Rondo** (3rdEye, BR.EXE, engine v2.48) was found by trying the schemes: its executable's
name went into GameMap. Its 15,857 files come out whole (OGV.OGV of BR_D.WAR is a copy of its
executable). Its save thumbnail (244 x 183 from blocks of 3 x 3) and the copy of its rows ran as
x86 code until they had C#. Swept: 80 scenarios, every one to its end (the speakers' names are
lines of their own).

**Shojo Mama** (桃色劇場, SHOJOMAMA.EXE, engine v2.49): its 2,347 files come out whole; its save
thumbnail (104 x 78 from blocks of 7 x 7) and the copy of its rows needed C#. Swept: 26
scenarios, every one to its end.

**Boku Igai no Otoko o Shiranai Kanojo** (Material, MATNTR.exe, engine v2.49): its 3,340 files
come out whole. Its START asks which renderer the engine has and its filters (`04E7`, read from
v2.50's handler: the renderer `04E8` last set, -1 for GDI as RIO.INI has it) to go back to them
when another fails. `FDF2` and `FE10` are only in the branch its menus take for a state they do
not know (an error), never reached. Five routines are builds of known ones ("ret" for "ret 4", or
other padding: xor32, both thumbnails, wcsindex, enlarge16). Its TOPMENU.SCN calls the title,
then starts the game's module when the title left 7 in b[43] (0 at boot starts nothing): "Play
from here" makes the call a jump to the block that starts t\..._MAI.SCN (Hitozuma Gui's is the
same; swept again, the same as before). Swept: 79 scenarios, every one to its end (messages of
several lines).

**Sorcery Jokers** (3rdEye, SJS.exe, engine v2.50, 1920 x 1080), the Japanese release of the
English one above: its 15,407 files come out whole. Five routines needed C#: three of its save
thumbnail (856 x 482 from blocks of 2 x 2 of a picture 1920 wide, its rows copied, then made
32-bit; the English release has the same three, which no sweep reached), its blank S25 (the
English one's without clearing first) and a count of the set pixels in three squares of 32 x 32,
each the same bytes as its x86 code on random cases. Swept: 101 scenarios, every one to its end
(B001.TXT shows its last line and then stands at the game's map of routes: "done (end)").

**Gohoushi Nurse ~Mayonaka no Kyousei Call~** (Hot Pink, GHNURSE.exe, engine v2.50, 1280 x 720)
and **Lovecha ~Tsumasakidachi de, Hitomi o Tojite~** (Tangerine, LOVECHA.EXE, v2.50; its .exe
went into GameMap) share two routines of their saves, a copy of 99 rows of 528 bytes and a 24 x
24 mask (Re: Rem Plus's mask28 with 24), now C#. Their 1,673 and 3,836 files come out whole.
Swept: 19 and 78 scenarios, every one to its end.

**Nukige Mitai na Shima ni Sunderu... 2**'s window size setting (960 x 540, 1280 x 720, 1600 x 900, 1920 x 1080, kept in its
saved settings) asks the engine for a window of that size with `0A00 w, h` and keeps its 1600 x 900
surfaces: the engine stretches the screen into the window, and START takes the mouse of `0456` in
the window's pixels, (x * 1600 + w / 2) / w, gives `0457` points in them, and in full screen the
parts `07D0` shows too. The players kept the window at 1600 x 900 and gave `0456` the screen's
points, so after another size the clicks missed (the keys still chose); they keep the size 0A00
asks for now and give and take the mouse in it (tried on the Switch at 1280 x 720).

**Nukige Mitai na Shima ni Sunderu** (Qruppo, NUKITASHI.EXE, engine v2.50, 1600 x 900, with
RIOSUB.DLL) and its sequel **Nukige Mitai na Shima ni Sunderu... 2** (NUKITASHI2.EXE) run the
same picture routines, eight of them without C# until now (each the same bytes as its x86 code on
random cases): enlargements of their pictures to 1600 x 900 (two, three and four times, and by
3:2 - 1600 is not three times a whole number, so the rows of three overlap the last ones by a
few bytes, as the x86 code writes them), and for the save thumbnail 233 x 131 made 32-bit, a
mask of 44 x 44, its frame cleared and its first bytes scaled. The sequel's archives
(NUKITASHI2_*.WAR) were taken for the first game's, whose name is in theirs: its .exe went into
GameMap, and its DecodeBin date is 20190329 (`ScnTools datefind`); then its 18,231 files come out
whole. Swept: the first, 133 scenarios, every one to its end; the second, 122, every one to its
end (2026-11-05) once its heap could go above 2 GB: NUKITASHI2.EXE is large address aware, and
its 02_C23.TXT has 1.1 GB of the scripts' heap in use when it asks for a block of 190 MB (heap
peak 1,513 MB; engine-notes.md, "Heap").

**Nakadashi Trilogy**: its new game, **Miko Dashi** (巫女だし, Cdrive, MIKODS.EXE, engine v2.47),
was tried (the trilogy's other two, the earlier Nakadashi Hara Maid games, are KiriKiri games). Its
.exe went into GameMap; its 7,449 files come out whole. Its START checks its executable twice:
`03C2` gives this one's checksum (v ^ 306723180 = 228471671), and it reads the .exe whole and
compares it with X.WAV of MIKODS_D.WAR, a copy of it (its memcmp is an embedded routine, now C#).
The copy tried had an .exe altered in 52 bytes (another program's patch) and stopped there with
"Program File Error"; the player now gives the scripts the copy as its own executable (it runs
no .exe: it is the engine as it shipped, as for 03C2), so the game starts with any .exe, or
none. Five
more routines needed C# (builds of known ones: its thumbnail and its rows, NOT, enlarge16 with
the weight table i * 256 / sW), and its START 646B8, the scaling-down case of its zoom (1,124
instructions; no scenario of the sweep ran it), is written out in ScnVm.ScaleArea.cs, the same
bytes as its x86 code on random cases in each of its four cases (Pure Love!, Iyashinbo The Motion
and Gakushoku no Oba-san The Motion have it too, with each pixel's first byte made FF). Swept
(2026-11-05): 153 scenarios, every one to its end; 151 show their last message and then the
game stands at its menu of scenes (`$EX,0,019` ends each). SEN01 and SEN02 are its character
choices of a day (their one line the menu's title, which no text shows): three menus deep
(character, play style, situation), chosen by the clicks of the sweep's `auto` mode, they go on
to the scenario chosen. Such a scenario played from had Ctrl held for ever (held until the first
text shows, and a menu seen with Ctrl held takes no choice): now 10 seconds at most.

**Yoyogi Hitozuma Senmon Gakuin ~Nyuuzuma-tachi no Ennui~** (LUCHA!, YODUMA.EXE, engine v2.37
with YODUMA.INI) had no keys: CC Hospital's scheme opens its 10,506 files whole, so it has a
scheme of its own with those keys now (and its .exe in GameMap). Its START compares its
executable's icon resource with icon.bin of its archives: kernel32 FindResourceA and the three
after it read the resource from the .exe file. `0105` writes its FullScreen. Its rule wipe (MMX)
has C#, the same bytes as its x86 code on random cases. Engine v2.37 has its own opcode table,
read from its executable once decrypted as its `.riox` stub does it (engine-notes.md, "Engine
builds"): v2.47's operands for the most part, and the newer engines' handlers (the player takes
v2.34's below 2.35 only). Its START asks for frames system.s25 lacks (`04C8`), which the engine
before 2.40 does not count as an error. Swept: 492 scenarios, all to their end (63.0% of the
lines: messages of two lines, the second shown with the first, as in Ao no Juuai).

**Love & Piss ~Shoujo no Gaman ga Sekai o Sukuu~** (Bonbon Company, LOVEPISS.EXE, engine v2.49)
had no keys: its scheme came from its executable, whose code and the first 0x30000 bytes of its
data are encrypted by a `.riox` stub (engine-notes.md, "A scheme from the executable"). Its
5,522 files come out whole. Three routines needed C# (builds of known ones: its save thumbnail of
232 x 130, its rows, invert32), each the same bytes as its x86 code on random cases (ScnTools
routinecheck). Swept: 82 scenarios, every one to its end.

**Tekoire Princess! ~Boku ga Mienai Kimi no Tame~** (propeller, TEKOIRE.EXE, engine v2.37, the
budget release of 2006) opens with CC Hospital's keys (a new scheme of that name; all but one of
its 17,994 files come out whole: one OGV page's CRC is wrong outside the bytes the keys touch).
It needed `000E` / `0011`, `06DD` / `06DE` (v2.37's fade), `0263` and an XOR stream as C#
(engine-notes.md, "v2.37"). Its story is in SCN modules, not scenario TXT: a long run in ScnBoot
plays it. A run that only presses Return stops with the scripts' own "Not Enough Stack Area" at
about frame 112,900, and so does the original engine: PROL_02.SCN's info menu calls a START
routine (gosub 204, START 05524) that leaves 4 values on the stack each time, and the menu goes
on until each of its three topics has been read. Pressing Return picks the same topic each time,
so the stack fills; a player who reads the three topics leaves the menu after a few calls, and
the next module's load resets the stack. A run with the sweep's `auto` clicks (and
SCNBOOT_SWEEP_SHUFFLE=1, SCNBOOT_SWEEP_RETURN=0) went past that menu and its map of places to
Z_ITEM.SCN's room, where it found nothing to click; played through by hand (2026-11-05).

**Imouto Smile** (C:drive. / Citoron Soft, IMOSMILE.EXE, engine v2.47) had no keys: its scheme
came from its executable, encrypted by a `.riox` stub (engine-notes.md, "A scheme from the
executable"); its 19,425 files come out whole (OGV.OGV of IMOSMILE_D.WAR is not an Ogg file).
`03C2` gives its checksum (v ^ 306723180 = 969238634); `04EF` / `04F1` (its saved zoom) are
taken and change nothing. Four routines needed C# (builds of known ones: its 80 x 60 thumbnail,
its rows, an XOR stream, enlarge16 made opaque), each the same bytes as its x86 code on random
cases. Its zoom halves an 800 x 600 picture from one right before it in memory: the scale-down
routine (ScnVm.ScaleArea.cs) took the source to reach two rows further than it does and ran
those calls as x86 code (92 calls, 4 billion instructions in EVC15A); it now takes the rows and
columns the loops read, exactly. Swept: 260 scenarios, every one to its end (EVC15A's last line,
"…………", passes in the skip and the game stands at its menu of heroines, which the sweep counts
as stuck).

**S.D.I.-Sadistic Daughter Incident-** (Tangerine, SDI.EXE, v2.49) and **Sadistic Little**
(Tangerine, SLITTLE.EXE, v2.47) had no keys: their schemes came from their executables (S.D.I.'s
ExtraCrypt is a TestamentCrypt with its plug-in's table and its own DecodeBin date, 20131022).
Their files come out whole (2,421 and 2,812) and opcheck finds nothing missing. S.D.I. needed
nothing more (its routines were all known builds): swept, 37 scenarios, every one to its end.
Sadistic Little's XOR stream got C# (a build of the known one, 433,120 dwords; the same bytes as
its x86 code on random cases): swept, 96 scenarios, every one to its end.

**Hana to Otome ni Shukufuku o** (ensemble, HANAOTO.EXE, engine v2.46; Royal Bouquet is its fan
disc) had its scheme. Engine v2.46's opcodes are v2.47's (engine-notes.md, "Engine builds").
`03C2` gives its checksum (v ^ 306723180 = 222200098). Its scenarios have ruby (`{...}` over the
text since `$`), which the player now draws as the engine does (engine-notes.md, "The games of
2026-11-04"), and IN0605_01.TXT names a picture by its developer's full path
("d:\花と乙女に祝福を\script\dev\st\st0601bkl.s25"): a full path is found in the archives by
its file name. Swept: 208 scenarios, every one to its end.

**Kateinai Choukyou** (Guilty, KATEI.EXE, engine v2.31, 2004: the oldest engine tried) had its
scheme. Engine v2.31 has its own opcode table, read from its executable (engine-notes.md,
"Engine builds"); five opcodes its scripts have needed handlers (`02E6` / `02E7`, a byte / word
at the task's data pointer; `03DF` / `03E0`, a float made a whole number and back; `06AC`, a
sound's volume), and its text is drawn without antialiasing (TextOutA), which the player now
draws from the same glyphs (every pixel covered at least half in the text colour). Its story is
in SCN modules, not scenario TXT: run from its title in ScnBoot, it plays its first module to
the schedule of the month (a calendar where each day's training is chosen), which the clicks of
a run do not get past; no error.

**Yokorenbo ~Immoral Mother~** (Guilty+, YOKOREN.EXE, engine v2.44) had its scheme. Engine v2.44
has its own opcode table, read from its executable (engine-notes.md, "Engine builds"); its
scripts have no opcode the player lacks. `03C2` gives its checksum (v ^ 306723180 =
-1396214426). Two routines needed C# (builds of known ones: an XOR stream of 395,420 dwords,
and xor32 reading its arguments through the argument block), each the same bytes as its x86 code
on random cases. Swept: 113 scenarios, every one to its end.

**Vanquish** (forst, VANQ.EXE, engine v2.33: the same build as CLEAVAGE.EXE, the same addresses)
opens with its scheme and needed handlers for 14 opcodes its scripts have (ScnVm.Engine233.cs):
`0190` (its START loads Export.dll: answered as loaded; `0191`, the DLL's functions of its menu
that copies files out, is not run), `039C` (rotate right), `046A`, `073E`, `07C6`, `08CA`,
`08D4` (cursor, menu bar), `0A29` / `0A2A` (the install path made the current directory; its
registry value `InstPath`), `06E0` (a stream's volume in DirectSound's units) and `050A` (the
screen crossfaded from the old picture to the new one, the engine waiting in it). Its story is
103 movies (m\*.mpg) that main.scn plays one after another in a loop of `05B9` (the movie's
state), `05C0`, `0514` and `07D0` with no other wait: `05B9` is read as the other values v2.33
and v2.34 poll (a second read in a frame waits for the next frame). Run from its title with
clicks in the middle of the screen, it plays its movies to the end and back to its title, with
no error; the other branches of its choices were not taken.

**Cleavage** (Empress, CLEAVAGE.EXE, engine v2.33): its .exe went into GameMap (its scheme
existed; Ao no Juuai's keys open it too) and its 2,521 files come out whole. Engine v2.33 got its
own opcode table and the 11 handlers its scripts use that the player lacked (ScnVm.Engine233.cs;
engine-notes.md, "v2.33"), and its picture routines C# versions. Its story is in SCN modules, not
scenario TXT, so it was not swept: each of its two routes was run to its end in ScnBoot with
clicks (Teri, 34 modules, six times; Saya, 19 modules, started at its first module), with no
error.

Its two later releases have the same CLEAVAGE.EXE name and engine v2.37 (2026-12-31): the budget
release of 2007-02-23, and Future-Digi's in traditional Chinese (Big5; "[Rio Shiina v2.37]"). The
2005 game's keys do not decode their archives ("start.scn (START.SCN): Invalid zlib data"); CC
Hospital's do, all 2,521 and 2,522 files checked whole, and the player finds them by itself
(SchemeDetector.Fitting). Their saves go to the 2005 game's folder. The Chinese text is told from
the strings of the SCN modules (GameData::TextCodePage). Both play through: in scnboot each of the 53
modules of its two routes, started in place of the first one (`SCNBOOT_MODULE`), ran to the next one
with no error (TERI21's and TERI30's choices need the `safe` clicks), and each route ran from the
title's own button to its end and back to the title (Erika's by TERI32 to 34; TERI31's ending as a
module of its own). Sayaka's button on the title opens once Erika's route was finished.

**The games of 2026-11-11** (23 games tried at once with `tests/newgame.ps1`, swept on
2026-11-12): Engage Links, Helter Skelter, Yakata Jukujo, Chikan Circle 2, Chikan Densha Otoko 2
and Gaiden, Oshikake! Entremets, Intruder, Zettai Zetsumei Shoujo, Tsuyoimo x Yowaimo, Signalist
Stars!!, Shuukatsu Katei Kyoushi, Kinpatsu Tarou Monogatari, Draculius, Mahou Shoujo no Taisetsu
na Koto, Shokuinshitsu, Onegan!, Son of a ☆ Bitch, Sensei! Shite Ageru, Tenki Ane, Ryoumaden, Chou
Saiminjutsu Gakuen and Saimin Paradise!. What they needed:
- `03C2`'s checksums of Engage Links, Chikan Densha Otoko 2 and Gaiden, Tsuyoimo x Yowaimo, Mahou
  Shoujo no Taisetsu na Koto and Shokuinshitsu (each from the constant its START compares with).
- `044C` and `046A` (a cursor's file and shape: nothing to do), `050A` (a crossfade) and `05BA` (a
  movie's position in ms) for every engine, not only v2.34.
- GameMap: DRA.EXE (Draculius), YAKATA.EXE, TEACH.exe (Shokuinshitsu), SYUKATSU_PKG.EXE,
  BITCH.EXE and CHOSAIMIN.EXE, which its archives' name had matched with Saimin Seikatsu, whose keys
  leave 14,618 of its files not whole.
- Native versions of the builds of known routines (XOR streams, thumbnails, block copies, 24 to 32
  bits, shift32, enlarge32, CPUID in its "add eax" form) of Entremets, Helter Skelter, Mahou Shoujo,
  Tenki Ane, Ryoumaden, Sensei! Shite Ageru, Intruder, Kinpatsu Tarou and Onegan!, each the same
  bytes as its x86 code on random cases (ScnTools routinecheck); and Yakata Jukujo's lone `ret 4`.
  Entremets' zoom routines since 2026-11-23: its subpixel32 (Oreimo's with its arguments copied to
  its stack frame) and blend32 (Saimin Seikatsu's, other padding), and a scale32 of its own: Can
  Fes!'s without the loop for a first column of 0x80, whose rows then take that column's shared
  pixel from registers earlier rows left (ScnVm.Scale32.cs; 1,800 random cases the same bytes).
- Engage Links (v2.45) asks for frame 401 of a picture whose entry 401 is empty, a few frames into
  31 of its scenarios: up to 2.45 `04C8` / `04CB` take a missing frame as no error (it was below
  2.40 only).

What is left: Oshikake! Entremets' OA_115B.TXT stops at `0158`, the file e\OA_TTKB.S25 its archives
lack: the end of the trial version, which the full game does not reach. Chikan Densha Otoko
Gaiden's S01A.TXT ends in the train part, a movie playing over and over while the game waits for
the player's moves; the sweep does not click while a movie plays, so it ran out of frames there
(the other 61 scenarios to their end). Yakata Jukujo (v2.37) has its story in SCN modules, not
scenario TXT, so it was not swept: a run of 300,000 frames in ScnBoot with the sweep's `auto`
clicks (SCNBOOT_SWEEP_SHUFFLE=1, SCNBOOT_SWEEP_RETURN=0) went through 6,252 of its messages and a
movie with no error. Draculius' TM002B and TM002CD (over 7,000 lines
each) needed 150,000 frames. Yume Miru Egoist was not tried: the copy lacks RIO.INI and
EGOIST_S.WAR / EGOIST_T.WAR. The C++ player runs the same opcodes as the C# one in all of them
(3,000 frames each from the start).

**The games of 2026-11-19**: Mimi o Sumaseba, Saint, Toriko no Chigiri, Chikan Circle 3, Kiki Mimi
and both Majime to Sasayakareru games play through as they are; Niwaka Ane, Danchi Wife, Najimi
no Oba-chan, You~Gaku and Vestige needed:
- Danchi Wife's DecodeBin date, 0x20100405 (the scheme had 0x20080214): six S25 had a row of
  their table of rows outside the file. `ScnTools datefind` checks such rows now (a row starts
  where the one before it ends), which tells the date of this game; the dates of the games known
  before come out as they were.
- GameMap: NAZIMI~.exe and YOUGAKU.EXE (both opened by their schemes, found by trying them).
  You~Gaku's OGV.OGV in YOUGAKU_D.WAR is a copy of its .exe, not a sound.
- `03C2`'s checksums of Vestige (START 0x00618, 1510342675) and You~Gaku (0x004A8, 1682722154),
  and Vestige's `03ED` / `03EE` (the keyboard as DirectInput reads it; START reads Z and X).
- Native versions of the builds of known routines (Danchi Wife's enlarge16, Niwaka Ane's scale16
  and opaque enlarge16) and of Niwaka Ane's "mix two" (two pictures mixed by their shares, a
  pixel of first byte 0 taking the other's colour), the same as its x86 code (SCNBOOT_VERIFY_NATIVE).
- A script error stops the game only once `078B` asks the engine to report them, as the engine
  does: Danchi Wife's A0704B-2.TXT loads a background its archives lack (bg25d.S25, "the summer
  night sky" by the script's own comment) twice; 04B0 fails, the screen stays black under the
  point-of-view caption and the scene goes on, as in the shipped game.
Majime to Sasayakareru Ore o Jimi Kyonyuu no Nazuna (MAJIKAN02.EXE, v2.50, 2014) is a new scheme:
its HelperKey the 20 bytes 12 after the first IEND, its image the common JPEG and the bytes after
it to 44,145 (`mov eax, 0AC71h`), its plug-in Nukitashi 2's byte for byte (Nukitashi2Crypt, the
same key); all 2,074 files whole.

**EDEN IV** (Forester, EDEN4.EXE, 2003, engine v2.20: the oldest tried) opens with Ao no Juuai's
keys (a scheme of its own now). Its opcode table came from its executable (engine-notes.md,
"Engine builds"); `0580` (a movie's time, not done: the player's movies do not seek), `0581` (how
many times a looping movie came to its end) and `0654` were new, and `0579`'s second operand
loops the movie. Its story is in E4MAIN.SCN, not scenario TXT: 125 scenes, each a movie of m\ (129 MPEG
movies), a `switch` on `b[301]` (the scene to start at, which TOPMENU's MOVIE list sets: a new
game 0) and the scene after one by where the player clicks the picture (`0456` and a table of
rectangles). Some scenes are a room seen four ways (`bf2a` to `bf2d` and the like), a click
turning the view and one place leading out, which the bot's clicks do not find. As Cleavage, it
was run scene by scene: ScnBoot started at each of the 125 (`SCNBOOT_POKE=b301=N`, the auto
clicks, 60,000 frames), every one plays its movie and goes on with no error, the scenes after it
following (`b[600 + n]`, the scene seen, read at the end); the last (124, ls2 and ed.mpg) ends
the game and goes back to the title, whose MOVIE list then shows the scenes seen (2026-11-19).

**The games of 2026-11-19** (`tests/newgame.ps1` on each, then `tests/sweep.ps1`). Swept to
the end of every scenario (the Sweeping table): Manin Chijo Densha 2, Otome Chibaku Yuugi, Douryou
no Oku-san, Niizuma to Yuukaihan, Jukubo Gui, Onedari Onapet, Yume Miru Egoist, Tsukutori (each
scenario from tu_MAI's chapter menu, one click on its button), Classmate no Okaa-san, Wana II,
Stellula Eques Codex and ~Shokuzai~ (once `03C2` gave their checksums), Tsui☆Teru, Otome Juurin
Yuugi, Chikan Circle (its `FE2E` / `FE2F` in RIOT.SCN no sweep reached), Tentacle Busters, the
Nukitashi trial, Kichiku Nakadashi Suieibu, Dokodemo Sukishite, Metro Chikansen, Sis☆Pon, the three
Gakuen Pets (the first with @DecodeBin2) and Megane Choukyou (YuruPlusCrypt). Wana (two scenarios
out of frames), Houkago no Hoken'i (S0002.TXT out of frames) and Gibo to Oba (a story of SCN
modules, 300,000 frames without a fault) play. Start, the sweep finding no scenario (stories of SCN
modules, to be played as Cleavage's): Shinseki no Oba-san, Hitozuma OL, Death☆Meta (`06EB` in
STAFF.SCN), Sabae no Ou (`0064`, `0065`, `007A`, `00AA`, `06EB` missing), Omocha no Sensei, Puri-Puri
and Shi-Ka-E-Shi (v2.15, its own table Data/ScnOps/ops_v215.tsv read from FKS.EXE; its music is
a WAV with another header); Mikoko and Zansho Omimai stand at "Program Revision Error" in the sweep
(`03C2`, to run again as the Stellula games were). Stop: Chain Trap (v2.30, `0532`-`0534`), Reika
(696 files not whole), CC Hospital, Hachigatsu no Nostalgia (v2.20, `0532`, `0533`, `0138`-`013B`),
Kanawanu Koi no Monogatari (v2.11, `0475`, `08A2`, `08B6`), Nagagutsu wo Haita Deco
(GetSystemMetrics), ONE☆BOKU (v2.35, a name read where a number is) and Calendar Girl (Foster's
カレンダーガール, 2000, v2.02, which VNDB does not list as ShiinaRio, WARC with no keys; `08A2`). Not run yet: Baby, BE, Itsuka, Dokoka de,
Mahou no Shippo na Dai Ichi wa (no scheme of its own: its WARC 1.3 opens
with Ao no Juuai's keys, found by trying them) and Dai San wa, EDEN V, STAGE, Hana no Kioku
1-2-3, 4-5-6 and 7, Reizoku, Love Revo!! and Idol Koukai Chijoku Sex.

**The games of 2026-11-20** (the old engines' own tables and opcodes, engine-notes.md, "Engine
builds"). Idol Koukai Chijoku Sex plays through (26 scenarios, every one done). Mikoko (297 of
299 scenarios done, OP01.TXT out of frames; one routine still on the x86 interpreter) and Zansho
Omimai (`03C2`'s checksums of both; six long scenarios out of frames) play. Itsuka, Dokoka de
(v2.16, a story of SCN modules) plays: run from its title with the sweep's clicks for 150,000
frames, it went through 31 of its modules with no fault. Start, their stories of SCN modules not
played yet (the sweep's clicks stand at their titles or choose the title's own Quit): Baby, BE
(v2.11, as far as its first choice), Calendar Girl (v2.02), the three Hana no Kioku releases
(v2.10, v2.19 and v2.18), Kanawanu Koi no Monogatari (v2.11), Mahou no Shippo na Dai Ichi wa and
Dai San wa, EDEN V, STAGE and Hachigatsu no Nostalgia (v2.20; 19 routines of its scripts still
without C#),
Chain Trap and **EDEN ~FINAL~** (FORST, EDENF.EXE, 2004, v2.30: VNDB names no engine for it; its
archives open with Chain Trap's keys, a scheme of its own now). v2.30 has its own table
(Data/ScnOps/ops_v230.tsv, from EDENF.EXE: v2.31's but for `FE11`; Chain Trap's earlier build lacks
`0014` and `03CF`), and both show their logos from MI4 pictures (`0532`-`0534`, which the Switch
player has now too). From their titles, both ran 150,000 frames into their stories with no fault
(Chain Trap's CSIZUMA.SCN, its text a page at a time; EDEN ~FINAL~'s E6MAIN.SCN, a movie a scene).

**Later on 2026-11-20.** Play through now: Reizoku (50 scenarios), CC Hospital (244; Future-Digi's
release, its CCH.ini names the engine "[Rio Shiina v2.37]", which the player now takes as RIO.INI;
its START sets the main loop's pause with `004B`, and `004A` / `004C` read the pause settings:
kept, the player paces its frames itself; its table is v2.37's), and, their last scenarios run
again with 150,000 frames, Mikoko (OP01.TXT; its three routines without C# have native versions,
the thumbnail and the XOR stream checked against the x86 code), Zansho Omimai (six long
scenarios), Houkago no Hoken'i (S0002.TXT) and Wana (RSM01 / RSS01). Chikan Densha Otoko Gaiden's
S01A.TXT ends in its train part, where a movie loops while the game waits for a click (the sweep
does not click during movies): with Ctrl held and clicks in the middle (SCNBOOT_PRESS,
SCNBOOT_MOUSE, SCNBOOT_SWEEP_FROM after them) it goes on to S01B.TXT. Start now: Puri-Puri (its
START reads the clock at two places in a row and waits until they agree; the old engines' rule of
a clock read again waiting for the next frame now holds only where it was read already),
Omocha no Sensei (its START compares icon 2 of its executable with icon.bin: the player took
RK01_D.WAR, which GameMap names for the game too, for the executable; only .exe names are taken
now), Reika (its scheme had version 2390 and the image of the later engines: v2.33's, Cleavage's
Common2 image, opens all its 3,328 files) and Nagagutsu wo Haita Deco. ONE☆BOKU (v2.35) had no
table of its own: Data/ScnOps/ops_v235.tsv is read from its one.EXE (v2.34's operands, with
`0046`-`004A`, `00AA`-`00B1` and `045C` new and `007D`-`0080` gone), and 2.35 is one of the old
engines now (ScnVm.OldEngine). The old games of SCN modules (Baby, BE, Calendar Girl, the Hana no
Kioku releases, Hachigatsu no Nostalgia, Chain Trap, Kanawanu Koi no Monogatari and others) stand
at their first choices when run from their titles: the player's text step read the skip keys,
which took the click before the scripts' own `03EA` (the engines before 2.33 read none there;
now only 2.33 on do). Run from their titles with clicks in their message windows (the sweep's
grid clicks above them), they go on: Baby, BE through 32 of its 80 modules, Calendar Girl
from June 19 to its last day and an ending (33 of its 35 modules; its text came only once
`02DA` of 2.02 took its list by address: "_w%i" had printed a character delay of -2147483648),
the Hana no Kioku chapters to their ends (a wait of 4 ms on the performance counter, `03CA`, in a
loop that does not yield had stood still: the counter now goes on at each read). Puri-Puri and
Hitozuma OL stood in a `0084` that drew a text at once after a `_w`: its waits are off now.

**The games of SCN modules, module by module (2026-11-20, evening).** A story of SCN modules is
swept as the scenarios of the later games are: ScnBoot's `SCNBOOT_MODULE="first.scn=module.scn"`
starts the game from its title as it is (its menus set what they set) and reads another module in
place of the first one of the story; the run is done when the scripts read the module after it
("done (next module ...)"), stuck when no file is read for the first time for a while. Every
module of these ran to the next one with no error: the Hana no Kioku releases (1-2-3: the 16
modules of its four chapters; 4-5-6: 18, each chapter's from its own menu; 7: 6, from its
character select), Shi-Ka-E-Shi (26; FKS06 asks whether to save at its end, and its save screen
closes with the icon at its lower left; the staff roll lasts 150 s), Death☆Meta (211) and
Hitozuma OL (28). Mahou no Shippo na Dai Ichi wa and Dai San wa are a module each, played from
their titles to their ends (the same frame with the clicks in order and shuffled: no branches).
Omocha no Sensei is one module, GAMEMAIN.SCN, its parts one after another from its title: run
600,000 frames, every file it names was read (M04.OGV, X000, X004 and EV_WHITE are in its archive
but named by no script). Love Revo's minigames register a slot for a window message (`0849`
message, slot; `084A` takes it off, `0848` all): such a slot runs after the slot of `07E4` when
that message comes (ScnVm.Events.cs, from Aneiro's v2.49 build, 0x425040).

Later the same evening, with a save folder of its own for each run (`SCNBOOT_SAVES`: runs side
by side had read and held each other's saves), the old engines' `06E8` (a stream's state) read
again in a frame waiting for the next one (Calendar Girl's staff roll waits in a loop of it alone
until its music ends) and ScnBoot's music ending after its length: Hachigatsu no Nostalgia (16
modules), Calendar Girl (32), Kanawanu Koi no Monogatari (17), STAGE (67), Reika (89), Puri-Puri
(227), Ayakashibito (174), Shinseki no Oba-san (59) and Yakata Jukujo (220). Not story modules,
and not counted: the menus a title opens (Calendar Girl's MEMORIES, Kanawanu's OMODE), which stop
on a stack they lack when swapped in. Puri-Puri's T001_02 swapped in for T001_01 stops in START,
whose loop over a count T001_01 sets runs from 0 down and writes over memory; it plays after it.
Oba-san's STAFF goes on to the epilogue of the route taken (`a[400]`), none when swapped in.

Then Baby, BE (77 modules), Itsuka, Dokoka de (108; its RESULT menu, opened from the title, not
counted) and Chain Trap (its four routes) ran every module to the next one with fixed clicks (the
buttons sought had opened their backlogs and Baby, BE's navigator), and Vanquish (one module, its
103 scenes a switch on `b[301]` as EDEN IV's) was run scene by scene: each plays its movie and goes
on, the game overs and the staff roll back to the title, with no error. EFCLIB (Nagagutsu wo Haita
Deco, Sabae no Ou) logs a few characters to EFCDBG.TXT in every effect: a bare file name, which the
engine writes into its current folder, goes into the save folder now (it was a script error).

**Cruise☆Cruise** (Abelia / Guten Tag, KURUKURU.exe, 2009, engine v2.46): its executable is behind
Alpha-ROM (SETTEC); the user recovered its keys (a scheme of its own, ShiinaImage the common
image) and all 8,816 files of its seven archives come out whole. Its START wants 1378710625 from
`03C2` (the executable's checksum), and SRC_MAIN sorts with `0295`, the engine's comb sort
(Oreimo Plus's FUN_00416780: the gap a tenth of 13 smaller before each pass, 11 for 9 or 10, a
script slot comparing each element with the one a gap after it). Swept on 2026-11-20: its 131
scenarios all done, 87.1% of their lines.

**EDEN V and EDEN ~FINAL~** (FORST) are built as EDEN IV: one module, its scenes a switch on
`b[301]` (EDEN V 117, E5MAIN.SCN; EDEN ~FINAL~ 147, E6MAIN.SCN), each a movie of the game's folder.
Run scene by scene (`SCNBOOT_POKE=b301=N`, the auto clicks, 60,000 frames), every scene plays its
movie and goes on to another, or back to the title (the game overs and the endings), with no
error. Their rooms seen four ways loop a movie until the place leading out is clicked: ScnBoot's
clicks sought now start while a movie loops (a movie playing kept them from starting).

Gibo to Oba (170 modules, started from its title's Initial Start), Kateinai Choukyou (49) and
Sabae no Ou (984: 830 paragraphs, and its items and tips, which a paragraph calls and comes back
from, each swapped in for the first one its first paragraph calls) ran every module to the next
one with no error.

Nagagutsu wo Haita Deco (a gamebook: 865 numbered paragraphs, 38 items and 117 tips) ran every
module to the next one with no error: its battles with their dice, the paragraphs' links ("――999へ")
clicked; its items and tips swapped in for the first tip its first paragraph calls. PARA528 ends
the world at its paragraph 999: the game saves and quits there, as it means to.

**Raillore no Ryakudatsusha** (3rdEye, the Japanese DL release, RAILLORE_DL.EXE, v2.50): its scheme's
DecodeBin date was wrong (20080214: 17 pictures not whole); `ScnTools datefind` gave 20191021 and
all 26,695 files come out whole. Its blur is The Pillagers of Raillore's (blur32) with its work
buffers elsewhere (START 332351): the C# version, checked against its x86 code on 40 random
cases, byte for byte. Swept on 2026-11-21: its 130 scenarios all done. CHAP8_ACT4_EPI4 ends in a
staff roll timed to a song of 258 s (longer than the sweep's 9,000 frames of standing still: run
again with 30,000). CHAP3_ACT4_EPI3 ran out of the game's own picture arena in the sweep's skip
("Cannot Allocate Memory (F) : 534 + 8"): START makes it 540 MB (566231040), and The Pillagers of
Raillore, the later build, 550 MB; with 550 (RIO.INI `Opt_RealMemorySize_Free=550`, ScnBoot's
SCNBOOT_INI adds a key the file lacks now) it plays through. The C++ core gives this release 550
when its RIO.INI lacks the key (2026-12-02): CHAP3_ACT4_EPI3 plays through without it.
**Love Revo** (planpeace, v2.42) plays: from its title, the name entry, its schedule, its shop and
its first weeks (`0848`-`084A`); a whole year of its simulation was not played. Its GRAPH.SCN
draws a red line with an x86 routine of its own (05314, C# since 2026-11-30, checked against
the x86 code on random cases: no run here reached it).

**Chou Saiminjutsu Gakuen's web trial** (C:drive., CHOSAIMIN_TKB.exe, v2.49 in its RIO.INI, the
full game's scheme): its opening movie (mv\OP.mpg, `MovieMode=0`) stayed black, shown only by a
click's repaint (reported on GitHub, from Linux). Its START chooses GDI (`04E8` 0), and a copy
into the display surface was repainted from v2.50 on only - but this build's `0514` (0x423040,
through 0x422F30) and its other copies there end in 0x418780, whose GDI branch is InvalidateRect,
and so do those of every v2.49 executable that could be read: copies into the display surface
repaint from v2.49 on now (engine-notes.md). It is the only v2.49 game here whose movie is
copied there; the others' are layers. Its save thumbnail (START 8B3BF, 128 x 72 from
blocks of 8 x 8, Cleavage's code for 1024 x 576) and the copy of its rows (8B653) are C# now,
checked against the x86 code on 20 random cases each. Swept on 2026-11-22: its 17 scenarios all
done (99.7% of the lines).

## Sweeping

`tests/sweep.ps1 -Folder <game folder>` runs every scenario of a game through scnboot (the C++
core's test runner; the results below up to 0.9.1.2 are mostly the C# engine's ScnBoot, kept on
the branch `legacy-csharp-engine`), each from
its first line in a process of its own (four at a time): the game starts at once at that
scenario, as OpenShiina Tools' "Play from here" does (no logos, no title), and runs with Ctrl
held (the games' skip) while Return and clicks make the choices. A scenario is done when a line
of another one shows or every line of it has, or when it stands still after a line of its last
message ("done (end)": a game that waits at the end of a scenario, a later line may repeat an
earlier one's text); it is stuck when no new line shows for 9,000
frames (a movie playing is not counted), and is then run again with other clicks (the grid
without its lower right and with a row at 40%, then the middle only); it stopped when the scripts
stop. The summary gives the
lines shown of all, the slowest frames with the line then shown, and the peak of the scripts'
memory. Lines not shown are the branches of choices not taken, or lines shown with the one
before (Ao no Juuai's messages of two lines). What it does not check: the pictures (a scene that
draws wrong still runs), the waits and effects the skip leaves out, and what earlier scenarios
set (each scenario starts a new game). A game whose every scenario is done counts as playing
through.

The games that play through, swept on 2026-10-13 (Chiccha na Hanayome and Aneiro again on
2026-10-14; both Libras, Sorcery Jokers, Puchipuchi Idol Kouhosei, Gyaku Katei Kyoushi, Pure Love!,
School Saimin Paradise! and Sis△Camp on 2026-10-15; Tsugou no Ii Idol on 2026-10-17; Hin wa
Bokura no Fuku no Kami, Libra's fan disc, Iyashinbo The Motion and Damatte Watashi no Muko ni
Nare! on 2026-10-20; Gensou no Idea on 2026-10-21; Gakushoku no Oba-san The Motion on
2026-10-22; Raillore, Testament, Tori Colony, Kanojo ga Ore ni Kureta Mono, Royal Bouquet and
Hitozuma Gui on 2026-10-23 and 24; Saimin Seikatsu and Ren'ai Saimin on 2026-10-31; Oni ga Kuru
and Doushite Daite Kurenai no!? on 2026-11-03; Rin x Sen, Last Waltz, Ran→Sem, Bloody Rondo,
Tanetsuke Mura, Shojo Mama, Boku Igai no Otoko o Shiranai Kanojo, Gohoushi Nurse, Lovecha and
Nukige Mitai na Shima ni Sunderu on 2026-11-04, Hitozuma Gui, Raillore and Sorcery Jokers (English) again;
Miko Dashi and Nukige Mitai na Shima ni Sunderu... 2 on 2026-11-05; the games of 2026-11-11 on
2026-11-12, Notes; Chou Saiminjutsu Gakuen's trial on 2026-11-22): none stopped, none stuck, but for Entremets' trial end.

| Game | Scenarios | Lines shown |
|---|---|---|
| Ero-On! | 27 | 99.7% |
| Azu Plus | 39 | 99.9% |
| Oreimo Plus | 33 | 100% |
| Aneiro | 123 | 99.7% |
| Homu☆Plus | 37 | 100% |
| Yuru Plus | 49 | 99.9% |
| Sena Plus | 31 | 99.9% |
| Kuroneko Plus | 28 | 100% |
| Nyaru Plus | 26 | 99.9% |
| Rikka Plus | 24 | 99.9% |
| Maki Fes! | 28 | 99.6% |
| Re:Rem Plus | 25 | 100% |
| Ao no Juuai | 139 | 60.1% (messages of two lines, the second shown with the first) |
| Chuuchuu Nurse | 278 | 99.1% |
| Can Fes! | 379 | 99.4% |
| Bitch Nee-chan ga Seijun na Hazu ga Nai! | 106 | 99.9% |
| Bitch Shimai ga Seijun na Hazu ga Nai!! | 66 | 99.9% (TESTX1.TXT, a test file of the game's, shows nothing) |
| Bitch Gakuen ga Seijun na Hazu ga Nai!!? | 98 | 99.9% |
| Chuuni Hime no Teikoku | 50 | 59.9% (messages of two or three lines) |
| Chiccha na Hanayome ~Mada Mada Tsubomi da mon~ | 111 | 93.7% (the branches of choices not taken) |
| Kyuuketsuki no Libra | 105 | 99.6% |
| Libra of the Vampire Princess (English) | 131 | 96.2% (short lines of its H scenes, "\*Kiss\*.", passed in the skip; and the stand-in scenarios of the cut scenes, `_N`) |
| Sorcery Jokers (English) | 101 | 96.5% |
| Puchipuchi Idol Kouhosei | 66 | 99.0% |
| Gyaku Katei Kyoushi | 51 | 98.0% |
| Pure Love! | 172 | 98.1% |
| School Saimin Paradise! | 46 | 99.9% |
| Sis△Camp | 66 | 99.7% |
| Tsugou no Ii Idol | 80 | 99.7% |
| Hin wa Bokura no Fuku no Kami | 117 | 99.7% |
| Libra of the Vampire Princess: The Promise PLUS Homeworld (English) | 5 | 97.1% |
| Iyashinbo The Motion | 82 | 53.5% (messages of two lines, the second shown with the first) |
| Damatte Watashi no Muko ni Nare! | 163 | 61.0% (messages of two or three lines) |
| Gensou no Idea ~Oratorio Phantasm Historia~ | 70 | 77.7% (messages of two or three lines, and the branches of choices not taken) |
| Gakushoku no Oba-san The Motion | 68 | 57.5% (messages of two or three lines) |
| The Pillagers of Raillore (English) | 130 | 95.2% |
| Shinigami no Testament | 75 | 80.2% (messages of two or three lines) |
| Tojita Sekai no Tori Colony | 501 | 99.6% |
| Kanojo ga Ore ni Kureta Mono | 53 | 98.3% |
| Hana to Otome ni Shukufuku o Royal Bouquet | 44 | 98.1% |
| Hitozuma Gui ~Manbiki G-man Chijoku Nikki~ | 141 | 61.4% (messages of two lines, the second shown with the first) |
| Saimin Seikatsu ~Kousoku dakara Shikatanai!?~ | 181 | 95.9% (the branches of choices not taken) |
| Ren'ai Saimin ~Tsun na Kanojo ga Dereru Saimin~ | 215 | 99.5% |
| Oni ga Kuru | 80 | 91.3% (the branches of choices not taken) |
| Doushite Daite Kurenai no!? | 237 | 99.3% |
| Rin x Sen | 188 | 63.2% (messages of two or three lines, and the speaker's name, shown at once) |
| Last Waltz ~Hakudaku Mamire no Natsu Gasshuku~ | 130 | 52.6% (as Rin x Sen) |
| Ran→Sem | 169 | 58.4% (as Rin x Sen) |
| Bloody Rondo | 80 | 73.9% (the speakers' names, lines of their own) |
| Tanetsuke Mura | 380 | 62.0% (as Rin x Sen) |
| Shojo Mama | 26 | 98.0% |
| Boku Igai no Otoko o Shiranai Kanojo | 79 | 63.1% (as Rin x Sen) |
| Gohoushi Nurse ~Mayonaka no Kyousei Call~ | 19 | 98.9% |
| Lovecha ~Tsumasakidachi de, Hitomi o Tojite~ | 78 | 99.1% |
| Nukige Mitai na Shima ni Sunderu | 133 | 99.7% |
| Yoyogi Hitozuma Senmon Gakuin ~Nyuuzuma-tachi no Ennui~ | 492 | 63.0% (as Ao no Juuai) |
| Love & Piss ~Shoujo no Gaman ga Sekai o Sukuu~ | 82 | 98.9% |
| Imouto Smile | 260 | every scenario to its end (EVC15A: Notes) |
| S.D.I.-Sadistic Daughter Incident- | 37 | 99.5% |
| Sadistic Little | 96 | 99.5% |
| Yokorenbo ~Immoral Mother~ | 113 | 64.9% (as Rin x Sen) |
| Hana to Otome ni Shukufuku o | 208 | 99.2% |
| Nakadashi Trilogy (Miko Dashi) | 153 | 53.4% (messages of two lines, the second shown with the first) |
| Nukige Mitai na Shima ni Sunderu... 2 | 122 | 99.5% |
| Engage Links | 215 | 98.5% |
| Helter Skelter | 111 | 62.3% (messages of two or three lines, the second shown with the first) |
| Chikan Circle 2 | 46 | 56.2% (messages of two or three lines, the second shown with the first) |
| Chikan Densha Otoko 2 | 42 | 62.2% (messages of two or three lines, the second shown with the first) |
| Oshikake! Entremets | 218 | 61.8% (messages of two or three lines, the second shown with the first); OA_115B.TXT, the trial's end, stops (Notes) |
| Intruder | 272 | 99.6% |
| Zettai Zetsumei Shoujo | 93 | 99.0% |
| Tsuyoimo x Yowaimo | 19 | 99.5% |
| Signalist Stars!! | 106 | 75.6% (messages of two or three lines, the second shown with the first) |
| Shuukatsu Katei Kyoushi | 18 | 98.9% |
| Kinpatsu Tarou Monogatari | 18 | 99.7% |
| Draculius | 55 | 60.2% (messages of two or three lines, the second shown with the first) |
| Mahou Shoujo no Taisetsu na Koto | 286 | 63.2% (messages of two or three lines, the second shown with the first) |
| Shokuinshitsu | 25 | 99.8% |
| Onegan! | 218 | 94.8% |
| Son of a ☆ Bitch | 32 | 97.5% |
| Sensei! Shite Ageru | 96 | 99.9% |
| Tenki Ane | 54 | 98.1% |
| Ryoumaden ~Houkago no Rakuen~ | 117 | 99.8% |
| Chou Saiminjutsu Gakuen | 104 | 99.7% |
| Saimin Paradise! | 43 | 99.9% |
| Mimi o Sumaseba | 138 | 99.7% |
| Saint ~Aa Shu yo | 31 | 96.9% |
| Toriko no Chigiri | 189 | 61.0% (as Rin x Sen) |
| Chikan Circle 3 | 45 | 54.5% (as Rin x Sen) |
| Niwaka Ane | 155 | 99.7% |
| Kiki Mimi | 9 | 99.5% |
| Danchi Wife ~Hitozuma Nude Model no Kenshin~ | 179 | 62.9% (as Rin x Sen) |
| Najimi no Oba-chan | 124 | 57.3% (as Rin x Sen) |
| Majime to Sasayakareru Ore o Osananajimi no Risa | 13 | 99.9% |
| Majime to Sasayakareru Ore o Jimi Kyonyuu no Nazuna | 43 | 100% |
| You~Gaku | 173 | 99.8% |
| Vestige -Yaiba ni Nokoru wa Kimi no Omokage- | 184 | 98.4% |
| Manin Chijo Densha 2 | 29 | 71.6% |
| Otome Chibaku Yuugi | 128 | 53.2% |
| Douryou no Oku-san ~Netori Tsuma, Netorare Tsuma~ | 190 | 60.4% |
| Niizuma to Yuukaihan | 59 | 55.8% |
| Jukubo Gui ~Moto Guradoru no Okaa-san~ | 101 | 58.7% |
| Onedari Onapet | 300 | 73.9% |
| Yume Miru Egoist | 121 | 99.7% |
| Tsukutori | 75 | 98.9% |
| Classmate no Okaa-san | 114 | 58.6% |
| Wana II ~Gang Rape~ | 242 | 57.9% |
| Stellula Eques Codex | 92 | 57.5% |
| Tsui☆Teru | 80 | 67.7% |
| Otome Juurin Yuugi | 77 | 56.4% |
| Chikan Circle | 45 | 54.3% |
| Tentacle Busters | 83 | 43.3% |
| Nukige Mitai na Shima ni Sunderu [Trial] | 45 | 99.6% |
| Chou Saiminjutsu Gakuen [Trial] | 17 | 99.7% |
| Kichiku Nakadashi Suieibu | 36 | 51.9% |
| Dokodemo Sukishite Itsudemo Sukishite | 524 | 62.4% |
| Metro Chikansen  ~Kairaku Jousha Annai~ | 26 | 73.0% |
| Sis☆Pon ~Haramase♪ Gochisou-sama!~ | 9 | 99.4% |
| Gakuen Pets ~Houkago no Shiikusha~ | 26 | 95.6% |
| Stellula Eques ~Shokuzai no Himekishi~ | 55 | 61.1% |
| Gakuen Pets 2 ~Pool Side no Shiiku Katsudou~ | 42 | 98.8% |
| Gakuen Pets 3 ~Seieki Mamire no Toshokan~ | 49 | 99.9% |
| Megane Choukyou ~Megane Shoujo wa Ikan ni Shite Kimoota Kyoushi no Mono ni Natta ka~ | 49 | 95.3% |
| Idol Koukai Chijoku Sex | 26 | 99.6% |
| Reizoku ~Kyonyuu Shimai Choukyou Jugyou~ | 50 | 94.6% |
| CC Hospital | 244 | 44.1% |
| Mikoko | 299 | 64.4% |
| Zansho Omimai Moushiagemasu | 17 | 68.2% |
| ONE☆BOKU Faraway so close! | 361 | 64.8% |
| Houkago no Hoken'i ~Ane Juujoku~ | 24 | 54.2% |
| Wana ~Hakudaku Mamire no Houkago~ | 160 | 70.1% |

The sweep found three faults, all fixed (the third: Chuuni Hime's blur on the x86 interpreter,
12 s a frame, below in Notes): Bitch Gakuen ran out of the scripts' memory in
PRO02_02.TXT (a scene with three layers of one large event picture: the 16 MB rule of the 32-bit
memory had cut it into pieces, engine-notes.md section 10, "Flat memory"), and "Play from here"
cut a scenario longer than the game's first one short (START asks its length first).

## Updating

How a new game is tried and fixed, step by step: [adding-a-game.md](adding-a-game.md). When a
game's state changes:

1. In the **Games** table, set its **Status** to the row of the legend that fits and **Checked**
   to the date (YYYY-MM-DD); once it was run, its **ShiinaRio** column is the engine version
   START.SCN checks.
2. Under **Notes**, say what was checked and how (played, skipped with Ctrl, scnboot, swept),
   what was added for it, and what is known not to work.
3. When a platform was tried (a phone, Linux, macOS), add or update its row under **Platforms**
   with the device and what ran.
4. When it now plays through, update the README's count of the games that play (games, and
   releases where a game has more than one, as Libra's English one) and add it to the table
   under **Sweeping**; the commit message can name the game.

To see an opcode a game's scripts use that OpenShiina does not run yet, run it in `scnboot`
(`native/tools/scnboot`): it stops at the first one and prints it.
