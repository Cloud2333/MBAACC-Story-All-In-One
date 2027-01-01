#pragma once
#include "i18n/menu.h"
#include "i18n/gametext.h"
#include "i18n/windows_text.h"
namespace i18n::base_ui {
static_assert(int(AppLang::Jpn)==0 && int(AppLang::Eng)==1 && int(AppLang::Zh)==2 && int(AppLang::Kor)==3 && int(AppLang::Rus)==4 && int(AppLang::Fra)==5 && int(AppLang::Spa)==6);
inline constexpr auto& labels = kLabels;
inline constexpr auto& gameText = zhGameText;
inline constexpr auto& windowsText = textSites;
static_assert(labels[0].operand == 0x03620A && labels[0].literal == 0x1834E4 && std::string_view(labels[0].stock) == "DEFAULT");
static_assert(labels[1].operand == 0x0362B0 && labels[1].literal == 0x183508 && std::string_view(labels[1].stock) == "EXIT");
static_assert(labels[2].operand == 0x03749A && labels[2].literal == 0x1834E4 && std::string_view(labels[2].stock) == "DEFAULT");
static_assert(labels[3].operand == 0x037540 && labels[3].literal == 0x183508 && std::string_view(labels[3].stock) == "EXIT");
static_assert(labels[4].operand == 0x04CC62 && labels[4].literal == 0x184550 && std::string_view(labels[4].stock) == "CREATE ROOM");
static_assert(labels[5].operand == 0x04CD29 && labels[5].literal == 0x18455C && std::string_view(labels[5].stock) == "ROOM NAME");
static_assert(labels[6].operand == 0x04CDF0 && labels[6].literal == 0x1845E0 && std::string_view(labels[6].stock) == "ROOM CAPACITY");
static_assert(labels[7].operand == 0x04D029 && labels[7].literal == 0x1845C8 && std::string_view(labels[7].stock) == "PRIVATE SLOT(s)");
static_assert(labels[8].operand == 0x04D2A5 && labels[8].literal == 0x18465C && std::string_view(labels[8].stock) == "WIN COUNT");
static_assert(labels[9].operand == 0x04D458 && labels[9].literal == 0x184630 && std::string_view(labels[9].stock) == "TIMER SPEED");
static_assert(labels[10].operand == 0x04D64E && labels[10].literal == 0x1846C8 && std::string_view(labels[10].stock) == "ROTATION TYPE");
static_assert(labels[11].operand == 0x04D801 && labels[11].literal == 0x1846D8 && std::string_view(labels[11].stock) == "PLAYER SKILL");
static_assert(labels[12].operand == 0x04D9F7 && labels[12].literal == 0x184760 && std::string_view(labels[12].stock) == "LATENCY");
static_assert(labels[13].operand == 0x04EA4C && labels[13].literal == 0x1848C4 && std::string_view(labels[13].stock) == "BEGIN SEARCH");
static_assert(labels[14].operand == 0x04EB09 && labels[14].literal == 0x18465C && std::string_view(labels[14].stock) == "WIN COUNT");
static_assert(labels[15].operand == 0x04ECE9 && labels[15].literal == 0x184630 && std::string_view(labels[15].stock) == "TIMER SPEED");
static_assert(labels[16].operand == 0x04EF09 && labels[16].literal == 0x1846D8 && std::string_view(labels[16].stock) == "PLAYER SKILL");
static_assert(labels[17].operand == 0x04F0E9 && labels[17].literal == 0x1848F4 && std::string_view(labels[17].stock) == "LATENCY FILTER");
static_assert(labels[18].operand == 0x055A2C && labels[18].literal == 0x185044 && std::string_view(labels[18].stock) == "BEGIN MATCHING");
static_assert(labels[19].operand == 0x055AE9 && labels[19].literal == 0x185028 && std::string_view(labels[19].stock) == "AREA SETTINGS");
static_assert(labels[20].operand == 0x055C49 && labels[20].literal == 0x185074 && std::string_view(labels[20].stock) == "RP SETTINGS");
static_assert(labels[21].operand == 0x055DE9 && labels[21].literal == 0x1850BC && std::string_view(labels[21].stock) == "CONNECTION FILTER");
static_assert(labels[22].operand == 0x056009 && labels[22].literal == 0x18514C && std::string_view(labels[22].stock) == "COMPLETION RATE");
static_assert(labels[23].operand == 0x056169 && labels[23].literal == 0x185138 && std::string_view(labels[23].stock) == "TRAINING STANDBY");
static_assert(labels[24].operand == 0x0838A1 && labels[24].literal == 0x186860 && std::string_view(labels[24].stock) == "VERSUS");
static_assert(labels[25].operand == 0x084215 && labels[25].literal == 0x18684C && std::string_view(labels[25].stock) == "ARCADE");
static_assert(labels[26].operand == 0x0842BB && labels[26].literal == 0x186868 && std::string_view(labels[26].stock) == "TRAINING");
static_assert(labels[27].operand == 0x084318 && labels[27].literal == 0x1868DC && std::string_view(labels[27].stock) == "OPTION");
static_assert(labels[28].operand == 0x084375 && labels[28].literal == 0x1868E4 && std::string_view(labels[28].stock) == "RANKING");
static_assert(labels[29].operand == 0x0843D2 && labels[29].literal == 0x183B74 && std::string_view(labels[29].stock) == "NETWORK MODE");
static_assert(labels[30].operand == 0x08448C && labels[30].literal == 0x1868EC && std::string_view(labels[30].stock) == "RETURN TITLE");
static_assert(labels[31].operand == 0x0844E9 && labels[31].literal == 0x1868FC && std::string_view(labels[31].stock) == "EXIT GAME");
static_assert(labels[32].operand == 0x08459B && labels[32].literal == 0x1868A4 && std::string_view(labels[32].stock) == "PLAYER VS PLAYER");
static_assert(labels[33].operand == 0x0845FF && labels[33].literal == 0x1868B8 && std::string_view(labels[33].stock) == "PLAYER VS CPU");
static_assert(labels[34].operand == 0x084663 && labels[34].literal == 0x1868C8 && std::string_view(labels[34].stock) == "CPU VS CPU");
static_assert(labels[35].operand == 0x0846C7 && labels[35].literal == 0x1868D4 && std::string_view(labels[35].stock) == "REPLAY");
static_assert(labels[36].operand == 0x08478F && labels[36].literal == 0x184F28 && std::string_view(labels[36].stock) == "RETURN");
static_assert(labels[37].operand == 0x084F3C && labels[37].literal == 0x186908 && std::string_view(labels[37].stock) == "MAIN MENU");
static_assert(labels[38].operand == 0x086D4E && labels[38].literal == 0x186BE8 && std::string_view(labels[38].stock) == "DIFFICULTY");
static_assert(labels[39].operand == 0x086DB8 && labels[39].literal == 0x186BA0 && std::string_view(labels[39].stock) == "EASIEST");
static_assert(labels[40].operand == 0x086DF5 && labels[40].literal == 0x186BA8 && std::string_view(labels[40].stock) == "EASY");
static_assert(labels[41].operand == 0x086E32 && labels[41].literal == 0x184680 && std::string_view(labels[41].stock) == "NORMAL");
static_assert(labels[42].operand == 0x086E6F && labels[42].literal == 0x186BB0 && std::string_view(labels[42].stock) == "HARD");
static_assert(labels[43].operand == 0x086EAC && labels[43].literal == 0x186BB8 && std::string_view(labels[43].stock) == "HARDEST");
static_assert(labels[44].operand == 0x086F08 && labels[44].literal == 0x186C2C && std::string_view(labels[44].stock) == "DAMAGE LEVEL");
static_assert(labels[45].operand == 0x086F72 && labels[45].literal == 0x186C3C && std::string_view(labels[45].stock) == "LOWEST");
static_assert(labels[46].operand == 0x086FAF && labels[46].literal == 0x186C44 && std::string_view(labels[46].stock) == "LOW");
static_assert(labels[47].operand == 0x087029 && labels[47].literal == 0x186BF4 && std::string_view(labels[47].stock) == "HIGH");
static_assert(labels[48].operand == 0x087066 && labels[48].literal == 0x186BFC && std::string_view(labels[48].stock) == "HIGHEST");
static_assert(labels[49].operand == 0x0870B9 && labels[49].literal == 0x18465C && std::string_view(labels[49].stock) == "WIN COUNT");
static_assert(labels[50].operand == 0x0871F0 && labels[50].literal == 0x186C6C && std::string_view(labels[50].stock) == "WIN COUNT(VS)");
static_assert(labels[51].operand == 0x087327 && labels[51].literal == 0x184630 && std::string_view(labels[51].stock) == "TIMER SPEED");
static_assert(labels[52].operand == 0x087391 && labels[52].literal == 0x186C94 && std::string_view(labels[52].stock) == "INFINITY");
static_assert(labels[53].operand == 0x08753C && labels[53].literal == 0x186CEC && std::string_view(labels[53].stock) == "BGM VOLUME");
static_assert(labels[54].operand == 0x0875A6 && labels[54].literal == 0x185188 && std::string_view(labels[54].stock) == "OFF");
static_assert(labels[55].operand == 0x0876FD && labels[55].literal == 0x186D04 && std::string_view(labels[55].stock) == "SE VOLUME");
static_assert(labels[56].operand == 0x087767 && labels[56].literal == 0x185188 && std::string_view(labels[56].stock) == "OFF");
static_assert(labels[57].operand == 0x087AC9 && labels[57].literal == 0x186CB0 && std::string_view(labels[57].stock) == "STAGE ANIMATION");
static_assert(labels[58].operand == 0x087D21 && labels[58].literal == 0x186CCC && std::string_view(labels[58].stock) == "CHARACTER FILTER");
static_assert(labels[59].operand == 0x087F40 && labels[59].literal == 0x186D10 && std::string_view(labels[59].stock) == "REPLAY SAVE");
static_assert(labels[60].operand == 0x087FAA && labels[60].literal == 0x186D24 && std::string_view(labels[60].stock) == "MANUAL");
static_assert(labels[61].operand == 0x087FE7 && labels[61].literal == 0x186D8C && std::string_view(labels[61].stock) == "AUTO");
static_assert(labels[62].operand == 0x08803A && labels[62].literal == 0x186D9C && std::string_view(labels[62].stock) == "VIEW FPS");
static_assert(labels[63].operand == 0x088134 && labels[63].literal == 0x186DA8 && std::string_view(labels[63].stock) == "FRAME RATE");
static_assert(labels[64].operand == 0x088292 && labels[64].literal == 0x186D6C && std::string_view(labels[64].stock) == "SCREEN FILTER");
static_assert(labels[65].operand == 0x08838C && labels[65].literal == 0x186DF4 && std::string_view(labels[65].stock) == "SELECT LANGUAGE");
static_assert(labels[66].operand == 0x0883F6 && labels[66].literal == 0x186E0C && std::string_view(labels[66].stock) == "JAPANESE");
static_assert(labels[67].operand == 0x088433 && labels[67].literal == 0x186E18 && std::string_view(labels[67].stock) == "ENGLISH");
static_assert(labels[68].operand == 0x088486 && labels[68].literal == 0x186DB4 && std::string_view(labels[68].stock) == "KEYBOARD SETTING");
static_assert(labels[69].operand == 0x0884E3 && labels[69].literal == 0x186DC8 && std::string_view(labels[69].stock) == "CONTROLLER SETTING");
static_assert(labels[70].operand == 0x0885A4 && labels[70].literal == 0x186DE8 && std::string_view(labels[70].stock) == "RESOLUTION");
static_assert(labels[71].operand == 0x088715 && labels[71].literal == 0x186E5C && std::string_view(labels[71].stock) == "SCREEN MODE");
static_assert(labels[72].operand == 0x0887BC && labels[72].literal == 0x186E20 && std::string_view(labels[72].stock) == "WINDOW");
static_assert(labels[73].operand == 0x08880F && labels[73].literal == 0x186E30 && std::string_view(labels[73].stock) == "V-SYNC");
static_assert(labels[74].operand == 0x088909 && labels[74].literal == 0x186E38 && std::string_view(labels[74].stock) == "CHANGE SCREEN");
static_assert(labels[75].operand == 0x0889CA && labels[75].literal == 0x1834E4 && std::string_view(labels[75].stock) == "DEFAULT");
static_assert(labels[76].operand == 0x088A27 && labels[76].literal == 0x183508 && std::string_view(labels[76].stock) == "EXIT");
static_assert(labels[77].operand == 0x0A33B0 && labels[77].literal == 0x187C9C && std::string_view(labels[77].stock) == "CONTINUE");
static_assert(labels[78].operand == 0x0A3474 && labels[78].literal == 0x187DCC && std::string_view(labels[78].stock) == "COMMAND LIST");
static_assert(labels[79].operand == 0x0A34D1 && labels[79].literal == 0x187DC0 && std::string_view(labels[79].stock) == "VIEW SCREEN");
static_assert(labels[80].operand == 0x0A352E && labels[80].literal == 0x186DB4 && std::string_view(labels[80].stock) == "KEYBOARD SETTING");
static_assert(labels[81].operand == 0x0A358B && labels[81].literal == 0x186DC8 && std::string_view(labels[81].stock) == "CONTROLLER SETTING");
static_assert(labels[82].operand == 0x0A366F && labels[82].literal == 0x187DE8 && std::string_view(labels[82].stock) == "RESET ROUND");
static_assert(labels[83].operand == 0x0A36FE && labels[83].literal == 0x187DDC && std::string_view(labels[83].stock) == "NEXT ROUND");
static_assert(labels[84].operand == 0x0A3765 && labels[84].literal == 0x187D88 && std::string_view(labels[84].stock) == "PREVIOUS ROUND");
static_assert(labels[85].operand == 0x0A3826 && labels[85].literal == 0x187D6C && std::string_view(labels[85].stock) == "RETURN REPLAY FILE SELECT");
static_assert(labels[86].operand == 0x0A38D6 && labels[86].literal == 0x187DAC && std::string_view(labels[86].stock) == "CHARACTER SELECT");
static_assert(labels[87].operand == 0x0A39C6 && labels[87].literal == 0x1853F0 && std::string_view(labels[87].stock) == "RETURN MAIN MENU");
static_assert(labels[88].operand == 0x0D3FAB && labels[88].literal == 0x188B18 && std::string_view(labels[88].stock) == "REPLAY TIME DISPLAY");
static_assert(labels[89].operand == 0x0D4097 && labels[89].literal == 0x188B04 && std::string_view(labels[89].stock) == "REPLAY TYPE");
static_assert(labels[90].operand == 0x0D41BD && labels[90].literal == 0x188AD8 && std::string_view(labels[90].stock) == "REPLAY SLOT");
static_assert(labels[91].operand == 0x0D4305 && labels[91].literal == 0x1834E4 && std::string_view(labels[91].stock) == "DEFAULT");
static_assert(labels[92].operand == 0x0D43B6 && labels[92].literal == 0x184F28 && std::string_view(labels[92].stock) == "RETURN");
static_assert(labels[93].operand == 0x0D48FB && labels[93].literal == 0x188BC4 && std::string_view(labels[93].stock) == "ENEMY ACTION");
static_assert(labels[94].operand == 0x0D4BDA && labels[94].literal == 0x188BA4 && std::string_view(labels[94].stock) == "ENEMY DEFENCE");
static_assert(labels[95].operand == 0x0D4DAD && labels[95].literal == 0x188C88 && std::string_view(labels[95].stock) == "ENEMY DEFENCE TYPE");
static_assert(labels[96].operand == 0x0D4F2D && labels[96].literal == 0x188C64 && std::string_view(labels[96].stock) == "AIR RECOVERY");
static_assert(labels[97].operand == 0x0D5100 && labels[97].literal == 0x188C44 && std::string_view(labels[97].stock) == "DOWN RECOVERY");
static_assert(labels[98].operand == 0x0D532E && labels[98].literal == 0x188C24 && std::string_view(labels[98].stock) == "THROW RECOVERY");
static_assert(labels[99].operand == 0x0D5596 && labels[99].literal == 0x188CBC && std::string_view(labels[99].stock) == "REDUCE DAMAGE");
static_assert(labels[100].operand == 0x0D5716 && labels[100].literal == 0x1834E4 && std::string_view(labels[100].stock) == "DEFAULT");
static_assert(labels[101].operand == 0x0D57C5 && labels[101].literal == 0x184F28 && std::string_view(labels[101].stock) == "RETURN");
static_assert(labels[102].operand == 0x0D63F5 && labels[102].literal == 0x188DD8 && std::string_view(labels[102].stock) == "BATTLE SETTING");
static_assert(labels[103].operand == 0x0D64B9 && labels[103].literal == 0x188DA4 && std::string_view(labels[103].stock) == "ENEMY STATUS");
static_assert(labels[104].operand == 0x0D66A7 && labels[104].literal == 0x188DB4 && std::string_view(labels[104].stock) == "ENEMY SETTING");
static_assert(labels[105].operand == 0x0D6768 && labels[105].literal == 0x188D7C && std::string_view(labels[105].stock) == "DUMMY SETTING");
static_assert(labels[106].operand == 0x0D67CB && labels[106].literal == 0x188D8C && std::string_view(labels[106].stock) == "DUMMY RECORDING SLOT");
static_assert(labels[107].operand == 0x0D6930 && labels[107].literal == 0x188E40 && std::string_view(labels[107].stock) == "DUMMY RECORDING START");
static_assert(labels[108].operand == 0x0D6A83 && labels[108].literal == 0x188E58 && std::string_view(labels[108].stock) == "TRAINING DISPLAY");
static_assert(labels[109].operand == 0x0D6BD6 && labels[109].literal == 0x187DCC && std::string_view(labels[109].stock) == "COMMAND LIST");
static_assert(labels[110].operand == 0x0D6D29 && labels[110].literal == 0x186DB4 && std::string_view(labels[110].stock) == "KEYBOARD SETTING");
static_assert(labels[111].operand == 0x0D6DCF && labels[111].literal == 0x186DC8 && std::string_view(labels[111].stock) == "CONTROLLER SETTING");
static_assert(labels[112].operand == 0x0D6F22 && labels[112].literal == 0x187DC0 && std::string_view(labels[112].stock) == "VIEW SCREEN");
static_assert(labels[113].operand == 0x0D7075 && labels[113].literal == 0x187DAC && std::string_view(labels[113].stock) == "CHARACTER SELECT");
static_assert(labels[114].operand == 0x0D7165 && labels[114].literal == 0x1853F0 && std::string_view(labels[114].stock) == "RETURN MAIN MENU");
static_assert(labels[115].operand == 0x0D7230 && labels[115].literal == 0x188E18 && std::string_view(labels[115].stock) == "RETURN NETWORK MENU");
static_assert(labels[116].operand == 0x0D72A1 && labels[116].literal == 0x188E2C && std::string_view(labels[116].stock) == "RETURN TO THE ROOM");
static_assert(labels[117].operand == 0x0D73D7 && labels[117].literal == 0x188724 && std::string_view(labels[117].stock) == "RESTART");
static_assert(labels[118].operand == 0x0D747D && labels[118].literal == 0x187C9C && std::string_view(labels[118].stock) == "CONTINUE");
static_assert(labels[119].operand == 0x0D91DB && labels[119].literal == 0x188F6C && std::string_view(labels[119].stock) == "LIFE");
static_assert(labels[120].operand == 0x0D9377 && labels[120].literal == 0x188FE8 && std::string_view(labels[120].stock) == "MAGIC CIRCUIT");
static_assert(labels[121].operand == 0x0D9531 && labels[121].literal == 0x188FCC && std::string_view(labels[121].stock) == "GUARD GAUGE");
static_assert(labels[122].operand == 0x0D96CA && labels[122].literal == 0x188FB0 && std::string_view(labels[122].stock) == "GUARD QUALITY");
static_assert(labels[123].operand == 0x0D98BE && labels[123].literal == 0x188F94 && std::string_view(labels[123].stock) == "COUNTER HIT");
static_assert(labels[124].operand == 0x0D9ACB && labels[124].literal == 0x188FF8 && std::string_view(labels[124].stock) == "CRITICAL HIT");
static_assert(labels[125].operand == 0x0D9C11 && labels[125].literal == 0x1834E4 && std::string_view(labels[125].stock) == "DEFAULT");
static_assert(labels[126].operand == 0x0D9CC0 && labels[126].literal == 0x184F28 && std::string_view(labels[126].stock) == "RETURN");
static_assert(labels[127].operand == 0x0DA21B && labels[127].literal == 0x1890F4 && std::string_view(labels[127].stock) == "ATTACK DISPLAY");
static_assert(labels[128].operand == 0x0DA309 && labels[128].literal == 0x1890CC && std::string_view(labels[128].stock) == "INPUT DISPLAY");
static_assert(labels[129].operand == 0x0DA44F && labels[129].literal == 0x1834E4 && std::string_view(labels[129].stock) == "DEFAULT");
static_assert(labels[130].operand == 0x0DA4FE && labels[130].literal == 0x184F28 && std::string_view(labels[130].stock) == "RETURN");
static_assert(labels[131].operand == 0x0DB869 && labels[131].literal == 0x189178 && std::string_view(labels[131].stock) == "ONCE AGAIN");
static_assert(labels[132].operand == 0x0DB906 && labels[132].literal == 0x187DAC && std::string_view(labels[132].stock) == "CHARACTER SELECT");
static_assert(labels[133].operand == 0x0DB964 && labels[133].literal == 0x189184 && std::string_view(labels[133].stock) == "SAVE REPLAY");
static_assert(labels[134].operand == 0x0DB9F3 && labels[134].literal == 0x1853F0 && std::string_view(labels[134].stock) == "RETURN MAIN MENU");
static_assert(labels[135].operand == 0x12982C && labels[135].literal == 0x18B9F4 && std::string_view(labels[135].stock) == "YES");
static_assert(labels[136].operand == 0x129881 && labels[136].literal == 0x18B9F8 && std::string_view(labels[136].stock) == "NO");
static_assert(labels[137].operand == 0x12994F && labels[137].literal == 0x18CC44 && std::string_view(labels[137].stock) == "  OK  ");
static_assert(zhGameText[0] == "\xC1\xAC\xBB\xF7\xCA\xFD"); // TRAINING_COMBO
static_assert(zhGameText[1] == "\xC9\xCB\xBA\xA6"); // TRAINING_DAMAGE
static_assert(zhGameText[2] == "\xB6\xD4\xD5\xBD\xC9\xCB\xBA\xA6"); // TRAINING_VS_DAMAGE
static_assert(zhGameText[3] == "\xC9\xCB\xBA\xA6\xD0\xDE\xD5\xFD"); // TRAINING_HOSEI
static_assert(zhGameText[4] == "\xB7\xB4\xD7\xAA\xBD\xDA\xC5\xC4\xB3\xCD\xB7\xA3"); // TRAINING_PENALTY
static_assert(zhGameText[5] == "\xB4\xF2\xBB\xF7\xCE\xDE\xB5\xD0\xC9\xFA\xD0\xA7"); // TRAINING_DAGEKI_MUTEKI
static_assert(zhGameText[6] == "\xCD\xB6\xBC\xBC\xCE\xDE\xB5\xD0\xC9\xFA\xD0\xA7"); // TRAINING_NAGE_MUTEKI
static_assert(zhGameText[7] == "\xCE\xDE\xCA\xDC\xBB\xF7\xC5\xD0\xB6\xA8"); // TRAINING_YARARE
static_assert(zhGameText[8] == "\xB0\xD4\xCC\xE5"); // TRAINING_ARMOR
static_assert(zhGameText[9] == "\xB0\xD4\xCC\xE5\xC9\xFA\xD0\xA7"); // TRAINING_ARMOR_ON
static_assert(zhGameText[10] == "\xBD\xAB\xC7\xE5\xB3\xFD\xB2\xDB\xCE\xBB\x20\x25\x64\x20\xD6\xD0\xB5\xC4\xBC\xD9\xC8\xCB\xBB\xD8\xB7\xC5\xCA\xFD\xBE\xDD\xA1\xA3\xC8\xB7\xB6\xA8\xC2\xF0\xA3\xBF"); // TRAINING_REPLAY_INIT
static_assert(zhGameText[11] == "\xB2\xDB\xCE\xBB\x20\x25\x64\x20\xD2\xD1\xD3\xD0\xBC\xD9\xC8\xCB\xBB\xD8\xB7\xC5\xCA\xFD\xBE\xDD\xA1\xA3\xD2\xAA\xB8\xB2\xB8\xC7\xC2\xF0\xA3\xBF"); // TRAINING_REPLAY_WRITE
static_assert(zhGameText[12] == "\xD2\xAA\xB7\xB5\xBB\xD8\xBD\xC7\xC9\xAB\xD1\xA1\xD4\xF1\xBB\xAD\xC3\xE6\xC2\xF0\xA3\xBF"); // TRAINING_RETURN_CHARA
static_assert(zhGameText[13] == "\xD2\xAA\xB7\xB5\xBB\xD8\xD6\xF7\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // TRAINING_RETURN_MAIN
static_assert(zhGameText[14] == "\xD2\xAA\xB7\xB5\xBB\xD8\xCD\xF8\xC2\xE7\xB6\xD4\xD5\xBD\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // BATTLE_RETURN_NET
static_assert(zhGameText[15] == "\xD2\xAA\xB7\xB5\xBB\xD8\xD6\xF7\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // BATTLE_RETURN_MAIN
static_assert(zhGameText[16] == "\xD2\xAA\xB7\xB5\xBB\xD8\xBD\xC7\xC9\xAB\xD1\xA1\xD4\xF1\xBB\xAD\xC3\xE6\xC2\xF0\xA3\xBF"); // BATTLE_RETURN_CHARA
static_assert(zhGameText[17] == "\xD2\xAA\xB7\xB5\xBB\xD8\xC2\xBC\xCF\xF1\xD1\xA1\xD4\xF1\xBB\xAD\xC3\xE6\xC2\xF0\xA3\xBF"); // BATTLE_RETURN_REPLAY
static_assert(zhGameText[18] == "\xD2\xAA\xB7\xB5\xBB\xD8\xCD\xF8\xC2\xE7\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // BATTLE_RETURN_RANK
static_assert(zhGameText[19] == "\xD2\xAA\xB7\xB5\xBB\xD8\xB7\xBF\xBC\xE4\xC2\xF0\xA3\xBF"); // BATTLE_RETURN_PLAYER
static_assert(zhGameText[20] == "\xCF\xB5\xCD\xB3\xB2\xBB\xD6\xA7\xB3\xD6\xB4\xCB\xB5\xD8\xD6\xB7\xD7\xE5\xA1\xA3"); // NETWORK_ERROR1
static_assert(zhGameText[21] == "\xD5\xD2\xB2\xBB\xB5\xBD\xD4\xB6\xB3\xCC\xD3\xA6\xD3\xC3\xB3\xCC\xD0\xF2\xA1\xA3"); // NETWORK_ERROR2
static_assert(zhGameText[22] == "\xCE\xDE\xB7\xA8\xCF\xF2\xB7\xFE\xCE\xF1\xC6\xF7\xB7\xA2\xCB\xCD\xCA\xFD\xBE\xDD\xA1\xA3"); // NETWORK_ERROR3
static_assert(zhGameText[23] == "\xB4\xAB\xC8\xEB\xC1\xCB\xCE\xDE\xD0\xA7\xB5\xC4\xBB\xBA\xB3\xE5\xC7\xF8\xA1\xA3"); // NETWORK_ERROR4
static_assert(zhGameText[24] == "\xCE\xDE\xB7\xA8\xCA\xB6\xB1\xF0\xB2\xCE\xCA\xFD\xA1\xA3"); // NETWORK_ERROR5
static_assert(zhGameText[25] == "\xB4\xCB\xCC\xD7\xBD\xD3\xD7\xD6\xD2\xD1\xB1\xBB\xD5\xBC\xD3\xC3\xA1\xA3"); // NETWORK_ERROR6
static_assert(zhGameText[26] == "\xCC\xD7\xBD\xD3\xD7\xD6\xCA\xFD\xC1\xBF\xD2\xD1\xB4\xEF\xC9\xCF\xCF\xDE\xA1\xA3"); // NETWORK_ERROR7
static_assert(zhGameText[27] == "\xC4\xDA\xB4\xE6\xB2\xBB\xD7\xE3\xA1\xA3"); // NETWORK_ERROR8
static_assert(zhGameText[28] == "\xCA\xB9\xD3\xC3\xC1\xCB\xC9\xD0\xCE\xB4\xC1\xAC\xBD\xD3\xB5\xC4\xCC\xD7\xBD\xD3\xD7\xD6\xA1\xA3"); // NETWORK_ERROR9
static_assert(zhGameText[29] == "\xC1\xAC\xBD\xD3\xB3\xAC\xCA\xB1\xA1\xA3"); // NETWORK_ERROR10
static_assert(zhGameText[30] == "\xB5\xD8\xD6\xB7\xD6\xD0\xBA\xAC\xD3\xD0\xCE\xDE\xD0\xA7\xD7\xD6\xB6\xCE\xA1\xA3"); // NETWORK_ERROR11
static_assert(zhGameText[31] == "\xC1\xAC\xBD\xD3\xD6\xD0\xB6\xCF\xA1\xA3"); // NETWORK_ERROR12
static_assert(zhGameText[32] == "\xCE\xB4\xD6\xAA\xB4\xED\xCE\xF3\xA1\xA3"); // NETWORK_ERROR13
static_assert(zhGameText[33] == "\xC9\xD0\xCE\xB4\xD4\xD8\xC8\xEB\xCE\xC4\xB1\xBE\xCE\xC4\xBC\xFE\xA1\xA3"); // SCRIPT_ERROR
static_assert(zhGameText[34] == "\xB4\xB4\xBD\xA8\xCF\xDF\xB3\xCC\xCA\xA7\xB0\xDC\xA1\xA3"); // CHARADATA_ERROR
static_assert(zhGameText[35] == "\xC9\xE8\xB6\xA8\xCF\xF2\xC9\xCF\xB5\xC4\xB7\xBD\xCF\xF2\xBC\xFC\xA1\xA3"); // KEYCONFIG_UP
static_assert(zhGameText[36] == "\xC9\xE8\xB6\xA8\xCF\xF2\xCF\xC2\xB5\xC4\xB7\xBD\xCF\xF2\xBC\xFC\xA1\xA3"); // KEYCONFIG_DOWN
static_assert(zhGameText[37] == "\xC9\xE8\xB6\xA8\xCF\xF2\xD7\xF3\xB5\xC4\xB7\xBD\xCF\xF2\xBC\xFC\xA1\xA3"); // KEYCONFIG_LEFT
static_assert(zhGameText[38] == "\xC9\xE8\xB6\xA8\xCF\xF2\xD3\xD2\xB5\xC4\xB7\xBD\xCF\xF2\xBC\xFC\xA1\xA3"); // KEYCONFIG_RIGHT
static_assert(zhGameText[39] == "\xD3\xC3\xD3\xDA\xB4\xF2\xBF\xAA\xB2\xCB\xB5\xA5\xBB\xF2\xD4\xDD\xCD\xA3\xD3\xCE\xCF\xB7\xA1\xA3"); // KEYCONFIG_PAUSE
static_assert(zhGameText[40] == "\xD3\xC3\xD3\xDA\xD4\xDA\xB2\xCB\xB5\xA5\xD6\xD0\xC8\xB7\xC8\xCF\xA1\xA3\x5C\x6E\xA1\xF9\xBD\xA8\xD2\xE9\xD3\xEB\x20\x41\x20\xBC\xFC\xC9\xE8\xCE\xAA\xCD\xAC\xD2\xBB\xB0\xB4\xBC\xFC\xA1\xA3"); // KEYCONFIG_ENTER
static_assert(zhGameText[41] == "\xD3\xC3\xD3\xDA\xD4\xDA\xB2\xCB\xB5\xA5\xD6\xD0\xC8\xA1\xCF\xFB\xA1\xA3\x5C\x6E\xA1\xF9\xBD\xA8\xD2\xE9\xD3\xEB\x20\x42\x20\xBC\xFC\xC9\xE8\xCE\xAA\xCD\xAC\xD2\xBB\xB0\xB4\xBC\xFC\xA1\xA3"); // KEYCONFIG_CANCEL
static_assert(zhGameText[42] == "\xD3\xC3\xD3\xDA\xC7\xE1\xB9\xA5\xBB\xF7\xA1\xA3"); // KEYCONFIG_A
static_assert(zhGameText[43] == "\xD3\xC3\xD3\xDA\xD6\xD0\xB9\xA5\xBB\xF7\xA1\xA3"); // KEYCONFIG_B
static_assert(zhGameText[44] == "\xD3\xC3\xD3\xDA\xD6\xD8\xB9\xA5\xBB\xF7\xA1\xA3"); // KEYCONFIG_C
static_assert(zhGameText[45] == "\xD3\xC3\xD3\xDA\xB6\xDC\xB7\xC0\xA1\xA3"); // KEYCONFIG_D
static_assert(zhGameText[46] == "\xD3\xC3\xD3\xDA\xBF\xEC\xCB\xD9\xB6\xAF\xD7\xF7\xA1\xA3"); // KEYCONFIG_QA
static_assert(zhGameText[47] == "\xB9\xA6\xC4\xDC\xBC\xFC\x20\x31\xA1\xA3\x5C\x6E\xA1\xF9\xB4\xCB\xCF\xEE\xBF\xC9\xC1\xF4\xBF\xD5\xA1\xA3\x5C\x6E\xA1\xF9\xC7\xEB\xB1\xDC\xC3\xE2\xD3\xEB\xC6\xE4\xCB\xFB\xB0\xB4\xBC\xFC\xD6\xD8\xB8\xB4\xA1\xA3"); // KEYCONFIG_FC1
static_assert(zhGameText[48] == "\xB9\xA6\xC4\xDC\xBC\xFC\x20\x32\xA1\xA3\x5C\x6E\xA1\xF9\xB4\xCB\xCF\xEE\xBF\xC9\xC1\xF4\xBF\xD5\xA1\xA3\x5C\x6E\xA1\xF9\xC7\xEB\xB1\xDC\xC3\xE2\xD3\xEB\xC6\xE4\xCB\xFB\xB0\xB4\xBC\xFC\xD6\xD8\xB8\xB4\xA1\xA3"); // KEYCONFIG_FC2
static_assert(zhGameText[49] == "\xD3\xC3\xD3\xDA\xCD\xAC\xCA\xB1\xB0\xB4\xCF\xC2\x20\x41\x20\xBC\xFC\xD3\xEB\x20\x42\x20\xBC\xFC\xA1\xA3\x5C\x6E\xA1\xF9\xB4\xCB\xCF\xEE\xBF\xC9\xC1\xF4\xBF\xD5\xA1\xA3\x5C\x6E\xA1\xF9\xC7\xEB\xB1\xDC\xC3\xE2\xD3\xEB\xC6\xE4\xCB\xFB\xB0\xB4\xBC\xFC\xD6\xD8\xB8\xB4\xA1\xA3"); // KEYCONFIG_EX
static_assert(zhGameText[50] == "\xD0\xED\xBF\xC9\xD6\xA4\x20\x49\x44\x20\xB4\xED\xCE\xF3"); // LICENSE_ERROR
static_assert(zhGameText[51] == "\xCE\xDE\xB7\xA8\xB6\xC1\xC8\xA1\xD0\xED\xBF\xC9\xD6\xA4\x20\x49\x44\xA1\xA3\xD3\xCE\xCF\xB7\xBC\xB4\xBD\xAB\xCD\xCB\xB3\xF6\xA1\xA3"); // LICENSE_ERROR_FINISH
static_assert(zhGameText[52] == "\x44\x69\x72\x65\x63\x74\x33\x44\x20\xB3\xF5\xCA\xBC\xBB\xAF\xCA\xA7\xB0\xDC\xA1\xA3"); // STARTUP_ERROR1
static_assert(zhGameText[53] == "\xCE\xDE\xB7\xA8\xD4\xD8\xC8\xEB\xD3\xCE\xCF\xB7\xCA\xFD\xBE\xDD\xA1\xA3\x5C\x6E\xC7\xEB\xD6\xD8\xD0\xC2\xB0\xB2\xD7\xB0\xD3\xCE\xCF\xB7\xA1\xA3"); // STARTUP_ERROR2
static_assert(zhGameText[54] == "\xCE\xDE\xB7\xA8\xB4\xB4\xBD\xA8\x20\x44\x69\x72\x65\x63\x74\x33\x44\x20\xC9\xE8\xB1\xB8\xA1\xA3"); // STARTUP_ERROR3
static_assert(zhGameText[55] == "\xB1\xBE\xD7\xF7\xD2\xAA\xC7\xF3\xCF\xD4\xBF\xA8\xD6\xA7\xB3\xD6\x20\x53\x68\x61\x64\x65\x72\x20\x4D\x6F\x64\x65\x6C\x20\x33\x2E\x30\x20\xBB\xF2\xB8\xFC\xB8\xDF\xB0\xE6\xB1\xBE\xA1\xA3\x5C\x6E\xB5\xB1\xC7\xB0\xB5\xE7\xC4\xD4\xCE\xB4\xB4\xEF\xB5\xBD\xB4\xCB\xD2\xAA\xC7\xF3\xA1\xA3\x5C\x6E\xBC\xCC\xD0\xF8\xD4\xCB\xD0\xD0\xBF\xC9\xC4\xDC\xB3\xF6\xCF\xD6\xBA\xDA\xC6\xC1\xA1\xA2\xCD\xB8\xC3\xF7\xD0\xA7\xB9\xFB\xD2\xEC\xB3\xA3\xBB\xF2\xBF\xA8\xCB\xC0\xA1\xA3\x5C\x6E\xA3\xA8\xB5\xB1\xC7\xB0\xCF\xD4\xBF\xA8\xA3\xBA\x25\x73\xA3\xA9\x5C\x6E\x5C\x6E\xD2\xAA\xBC\xCC\xD0\xF8\xC2\xF0\xA3\xBF"); // STARTUP_ERROR4
static_assert(zhGameText[56] == "\xCF\xD4\xBF\xA8\xBC\xE6\xC8\xDD\xD0\xD4\xBC\xEC\xB2\xE9"); // STARTUP_ERROR5
static_assert(zhGameText[57] == "\xB6\xD4\xD5\xBD\xCA\xB1\xBC\xE4\xB9\xFD\xB3\xA4\xA3\xAC\xCE\xDE\xB7\xA8\xB1\xA3\xB4\xE6\xB1\xBE\xB3\xA1\xC2\xBC\xCF\xF1\xA1\xA3"); // WINNERDEMO_MENU1
static_assert(zhGameText[58] == "\xD2\xD1\xB1\xA3\xB4\xE6\xC2\xBC\xCF\xF1\xA1\xB8\x25\x73\xA1\xB9\xA1\xA3"); // WINNERDEMO_MENU2
static_assert(zhGameText[59] == "\xCE\xDE\xB7\xA8\xB1\xA3\xB4\xE6\xC2\xBC\xCF\xF1\xA1\xA3"); // WINNERDEMO_MENU3
static_assert(zhGameText[60] == "\xC2\xBC\xCF\xF1\xD2\xD1\xB1\xA3\xB4\xE6\xD4\xDA\xA1\xB8\x25\x73\xA1\xB9\xA1\xA3"); // WINNERDEMO_MENU4
static_assert(zhGameText[61] == "\xD2\xAA\xBD\xE1\xCA\xF8\xB6\xD4\xD5\xBD\xB2\xA2\xB7\xB5\xBB\xD8\xCD\xF8\xC2\xE7\xB6\xD4\xD5\xBD\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // WINNERDEMO_MENU5
static_assert(zhGameText[62] == "\xD2\xAA\xB7\xB5\xBB\xD8\xCD\xF8\xC2\xE7\xB6\xD4\xD5\xBD\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // WINNERDEMO_MENU6
static_assert(zhGameText[63] == "\xD2\xAA\xB7\xB5\xBB\xD8\xD6\xF7\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // CHARASELECT_RETURN_MAIN
static_assert(zhGameText[64] == "\xD2\xAA\xB7\xB5\xBB\xD8\xB1\xEA\xCC\xE2\xBB\xAD\xC3\xE6\xC2\xF0\xA3\xBF"); // GAMEMENU_RETURN_TITLE
static_assert(zhGameText[65] == "\xD2\xAA\xCD\xCB\xB3\xF6\xD3\xCE\xCF\xB7\xC2\xF0\xA3\xBF"); // GAMEMENU_RETURN_END
static_assert(zhGameText[66] == "\xC7\xEB\xB0\xB4\xCF\xC2\xD2\xAA\xB7\xD6\xC5\xE4\xB5\xC4\xB0\xB4\xBC\xFC\xA1\xA3"); // KEYSETTING_PRESS_KEY
static_assert(zhGameText[67] == "\x5C\x40\x43\x4F\x4C\x4F\x52\x40\x3C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x2C\x30\x3E\xA1\xA1\xA1\xA1\x5C\x40\x43\x4F\x4C\x4F\x52\x40\x3C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x3E\xC7\xEB\xB0\xB4\xCF\xC2\xD2\xAA\xB7\xD6\xC5\xE4\xB5\xC4\xB0\xB4\xBC\xFC\xA1\xA3\x5C\x6E\xB0\xB4\x20\x42\x41\x43\x4B\x20\xBC\xFC\xC7\xE5\xB3\xFD\xB0\xF3\xB6\xA8\xA1\xA3"); // KEYSETTING_PRESS_BUTTON
static_assert(zhGameText[68] == "\xD2\xAA\xC9\xBE\xB3\xFD\xD5\xE2\xB7\xDD\xC2\xBC\xCF\xF1\xC2\xF0\xA3\xBF"); // REPLAYLIST_DELETE
static_assert(zhGameText[69] == "\xC8\xB7\xC8\xCF\xA3\xBA\xB2\xA5\xB7\xC5\xA1\xA1\xC8\xA1\xCF\xFB\xA3\xBA\xB7\xB5\xBB\xD8\xA1\xA1\x53\x54\x41\x52\x54\xA3\xBA\xC9\xBE\xB3\xFD"); // REPLAYLIST_GUIDE
static_assert(zhGameText[70] == "\xD5\xFD\xD4\xDA\xB3\xF5\xCA\xBC\xBB\xAF"); // NET_MESSAGE_INIT
static_assert(zhGameText[71] == "\xD5\xFD\xD4\xDA\xCF\xC2\xD4\xD8"); // NET_MESSAGE_INITDOWNLOAD
static_assert(zhGameText[72] == "\xD5\xFD\xD4\xDA\xC9\xCF\xB4\xAB"); // NET_MESSAGE_INITUPLOAD
static_assert(zhGameText[73] == "\xD5\xFD\xD4\xDA\xCB\xD1\xCB\xF7"); // NET_MESSAGE_SEARCH
static_assert(zhGameText[74] == "\xD5\xFD\xD4\xDA\xB2\xE2\xC1\xBF\xCD\xF8\xC2\xE7\xD1\xD3\xB3\xD9"); // NET_MESSAGE_RTTCHECKING
static_assert(zhGameText[75] == "\xD5\xFD\xD4\xDA\xC1\xAC\xBD\xD3"); // NET_MESSAGE_CONNECT
static_assert(zhGameText[76] == "\xD5\xFD\xD4\xDA\xB4\xB4\xBD\xA8\xB7\xBF\xBC\xE4"); // NET_MESSAGE_CREATE
static_assert(zhGameText[77] == "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4"); // NET_MESSAGE_MATCHING
static_assert(zhGameText[78] == "\xD5\xFD\xD4\xDA\xC8\xA1\xCF\xFB"); // NET_MESSAGE_CANCEL
static_assert(zhGameText[79] == "\xD5\xFD\xD4\xDA\xCD\xAC\xB2\xBD"); // NET_MESSAGE_SYNC
static_assert(zhGameText[80] == "\xD5\xFD\xD4\xDA\xCD\xA8\xD0\xC5"); // NET_MESSAGE_SERVERCONNECT
static_assert(zhGameText[81] == "\xD5\xFD\xD4\xDA\xC9\xCF\xB4\xAB\xC2\xBC\xCF\xF1"); // NET_MESSAGE_REPLAYUPLOADING
static_assert(zhGameText[82] == "\xD5\xFD\xD4\xDA\xCF\xC2\xD4\xD8\xC2\xBC\xCF\xF1"); // NET_MESSAGE_REPLAYDOWNLOADING
static_assert(zhGameText[83] == "\xD2\xD1\xD5\xD2\xB5\xBD\xB6\xD4\xCA\xD6\xA1\xA3"); // NET_MESSAGE_MATCHING_SUCCESS
static_assert(zhGameText[84] == "\xCD\xF8\xC2\xE7\xB3\xF5\xCA\xBC\xBB\xAF\xCA\xA7\xB0\xDC\xA1\xA3"); // NET_MESSAGE_ERROR_INIT
static_assert(zhGameText[85] == "\xD3\xEB\x20\x53\x74\x65\x61\x6D\x20\xB7\xFE\xCE\xF1\xC6\xF7\xB5\xC4\xC1\xAC\xBD\xD3\xD6\xD0\xB6\xCF\xA1\xA3\x5C\x6E\xBC\xB4\xBD\xAB\xB7\xB5\xBB\xD8\xD6\xF7\xB2\xCB\xB5\xA5\xA1\xA3"); // NET_MESSAGE_ERROR_DISCONNECT
static_assert(zhGameText[86] == "\xC4\xE3\xB5\xC4\xD5\xCB\xBB\xA7\xD2\xD1\xC6\xF4\xD3\xC3\xBC\xD2\xB3\xA4\xBF\xD8\xD6\xC6\xA1\xA3\x5C\x6E\xCE\xDE\xB7\xA8\xCA\xB9\xD3\xC3\xD4\xDA\xCF\xDF\xB7\xFE\xCE\xF1\xA1\xA3"); // NET_MESSAGE_ERROR_RATING_AGE
static_assert(zhGameText[87] == "\xB4\xB4\xBD\xA8\xB7\xBF\xBC\xE4\xCA\xB1\xB7\xA2\xC9\xFA\xB4\xED\xCE\xF3\xA1\xA3"); // NET_MESSAGE_ERROR_CREATE
static_assert(zhGameText[88] == "\xB7\xBF\xBC\xE4\xC3\xFB\xB3\xC6\xCE\xDE\xD0\xA7\xA1\xA3"); // NET_MESSAGE_ERROR_SESSIONNAME
static_assert(zhGameText[89] == "\xC6\xA5\xC5\xE4\xCA\xA7\xB0\xDC\xA1\xA3"); // NET_MESSAGE_ERROR_MATCHING
static_assert(zhGameText[90] == "\xCB\xD1\xCB\xF7\xB7\xBF\xBC\xE4\xCA\xB1\xB7\xA2\xC9\xFA\xB4\xED\xCE\xF3\xA1\xA3"); // NET_MESSAGE_ERROR_SEARCH
static_assert(zhGameText[91] == "\xCA\xDC\xCD\xA8\xD0\xC5\xCB\xD9\xB6\xC8\xCF\xDE\xD6\xC6\xA3\xAC\xCE\xDE\xB7\xA8\xBC\xD3\xC8\xEB\xB7\xBF\xBC\xE4\xA1\xA3"); // NET_MESSAGE_ERROR_RTTFILTER
static_assert(zhGameText[92] == "\xCE\xDE\xB7\xA8\xC1\xAC\xBD\xD3\xB7\xBF\xBC\xE4\xA1\xA3"); // NET_MESSAGE_ERROR_CONNECT
static_assert(zhGameText[93] == "\xB7\xBF\xBC\xE4\xD2\xD1\xC2\xFA\xA1\xA3"); // NET_MESSAGE_ERROR_OVER
static_assert(zhGameText[94] == "\xD3\xCE\xCF\xB7\xB0\xE6\xB1\xBE\xB2\xBB\xD2\xBB\xD6\xC2\xA3\xAC\xC1\xAC\xBD\xD3\xCA\xA7\xB0\xDC\xA1\xA3"); // NET_MESSAGE_ERROR_VERSION
static_assert(zhGameText[95] == "\xB0\xE6\xB1\xBE\xB2\xBB\xD2\xBB\xD6\xC2\xA3\xAC\xCE\xDE\xB7\xA8\xB2\xA5\xB7\xC5\xD5\xE2\xB7\xDD\xC2\xBC\xCF\xF1\xA1\xA3"); // NET_MESSAGE_ERROR_REPLAYVERSION
static_assert(zhGameText[96] == "\xC1\xAC\xBD\xD3\xD6\xD0\xB6\xCF\xA3\xAC\xBB\xF2\xB6\xD4\xCA\xD6\xC3\xBB\xD3\xD0\xCF\xEC\xD3\xA6\xA1\xA3"); // NET_MESSAGE_ERROR_RANKMATCH_LOSTBATTELER
static_assert(zhGameText[97] == "\xD3\xEB\xB6\xD4\xD5\xBD\xCD\xE6\xBC\xD2\xB5\xC4\xC1\xAC\xBD\xD3\xD6\xD0\xB6\xCF\xA1\xA3"); // NET_MESSAGE_ERROR_RANKMATCH_LEAVEBATTELER
static_assert(zhGameText[98] == "\xC1\xAC\xBD\xD3\xD6\xD0\xB6\xCF\xA3\xAC\xBB\xF2\xB7\xBF\xD6\xF7\xC3\xBB\xD3\xD0\xCF\xEC\xD3\xA6\xA1\xA3"); // NET_MESSAGE_ERROR_PLAYERMATCH_HOSTLOST
static_assert(zhGameText[99] == "\xC4\xE3\xD2\xD1\xB1\xBB\xB7\xBF\xD6\xF7\xD2\xC6\xB3\xF6\xB7\xBF\xBC\xE4\xA1\xA3"); // NET_MESSAGE_ERROR_PLAYERMATCH_KICKED
static_assert(zhGameText[100] == "\xB7\xBF\xBC\xE4\xD2\xD1\xBD\xE2\xC9\xA2\xA1\xA3"); // NET_MESSAGE_ERROR_PLAYERMATCH_BREAKUP
static_assert(zhGameText[101] == "\xD3\xEB\xB6\xD4\xD5\xBD\xCD\xE6\xBC\xD2\xB5\xC4\xC1\xAC\xBD\xD3\xD6\xD0\xB6\xCF\xA1\xA3"); // NET_MESSAGE_ERROR_PLAYERMATCH_LEAVEBATTELER
static_assert(zhGameText[102] == "\xCD\xF8\xC2\xE7\xD1\xD3\xB3\xD9\xB5\xBC\xD6\xC2\xD3\xEB\xD6\xF7\xBB\xFA\xB6\xCF\xBF\xAA\xC1\xAC\xBD\xD3\xA1\xA3\x5C\x6E\xB9\xDB\xD5\xBD\xBD\xE1\xCA\xF8\xA3\xAC\xBC\xB4\xBD\xAB\xB7\xB5\xBB\xD8\xCD\xF8\xC2\xE7\xB2\xCB\xB5\xA5\xA1\xA3"); // NET_MESSAGE_ERROR_PLAYERMATCH_SPECTATE_OVER
static_assert(zhGameText[103] == "\xCD\xE6\xBC\xD2\xB5\xC4\xB5\xC7\xC2\xBC\xD7\xB4\xCC\xAC\xD2\xD1\xB1\xE4\xB8\xFC\xA1\xA3\x5C\x6E\xBC\xB4\xBD\xAB\xB7\xB5\xBB\xD8\xB1\xEA\xCC\xE2\xBB\xAD\xC3\xE6\xA1\xA3"); // NET_MESSAGE_ERROR_SIGNCHANGE
static_assert(zhGameText[104] == "\xCE\xDE\xB7\xA8\xBB\xF1\xC8\xA1\xC5\xC5\xD0\xD0\xB0\xF1\xA1\xA3"); // NET_MESSAGE_ERROR_WEEKRANK
static_assert(zhGameText[105] == "\xD4\xC6\xB9\xA6\xC4\xDC\xC9\xD0\xCE\xB4\xC6\xF4\xD3\xC3\xA1\xA3"); // NET_MESSAGE_CLOUD_ERROR_00
static_assert(zhGameText[106] == "\xB8\xC3\xCD\xE6\xBC\xD2\xCE\xB4\xC6\xF4\xD3\xC3\xD4\xC6\xB9\xA6\xC4\xDC\xA1\xA3"); // NET_MESSAGE_CLOUD_ERROR_01
static_assert(zhGameText[107] == "\xC8\xE7\xB9\xFB\xB8\xFC\xB8\xC4\xC1\xCB\xD4\xC6\xB9\xA6\xC4\xDC\xC9\xE8\xD6\xC3\xA3\xAC\x5C\x6E\xC7\xEB\xCD\xCB\xB3\xF6\xB2\xA2\xD6\xD8\xD0\xC2\xBD\xF8\xC8\xEB\xCD\xF8\xC2\xE7\xB6\xD4\xD5\xBD\xA1\xA3"); // NET_MESSAGE_CLOUD
static_assert(zhGameText[108] == "\xC7\xEB\xD4\xDA\xC9\xE8\xD6\xC3\xD6\xD0\xC6\xF4\xD3\xC3\x20\x53\x74\x65\x61\x6D\x20\xD4\xC6\xA1\xA3"); // NET_MESSAGE_RANK_CLOUD
static_assert(zhGameText[109] == "\xBD\xA8\xD2\xE9\xD4\xDA\xC9\xE8\xD6\xC3\xD6\xD0\xC6\xF4\xD3\xC3\x20\x53\x74\x65\x61\x6D\x20\xD4\xC6\xA1\xA3"); // NET_MESSAGE_PLAYER_CLOUD
static_assert(zhGameText[110] == "\x53\x74\x65\x61\x6D\x20\xD4\xC6\xCE\xB4\xC6\xF4\xD3\xC3\xA3\xAC\xD5\xBD\xBC\xA8\xCE\xB4\xC4\xDC\xB8\xFC\xD0\xC2\xA1\xA3"); // NET_MESSAGE_RESULT_CLOUD
static_assert(zhGameText[111] == "\xD5\xD2\xB2\xBB\xB5\xBD\xCD\xE6\xBC\xD2\xD7\xCA\xC1\xCF\xA1\xA3\xD2\xAA\xB4\xB4\xBD\xA8\xD0\xC2\xD7\xCA\xC1\xCF\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_INFO_CREATE
static_assert(zhGameText[112] == "\xCE\xDE\xB7\xA8\xBB\xF1\xC8\xA1\xCD\xE6\xBC\xD2\xD7\xCA\xC1\xCF\xA1\xA3\xD2\xAA\xD6\xD8\xCA\xD4\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_INFO_RETRY
static_assert(zhGameText[113] == "\xB4\xB4\xBD\xA8\xD0\xC2\xD7\xCA\xC1\xCF\xBB\xE1\xD6\xD8\xD6\xC3\xCD\xE6\xBC\xD2\xD7\xCA\xC1\xCF\xA1\xA3\xC8\xB7\xB6\xA8\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_INFO_RECREATE
static_assert(zhGameText[114] == "\xB7\xFE\xCE\xF1\xC6\xF7\xD6\xD0\xD3\xD0\xC4\xE3\xB5\xC4\xCD\xE6\xBC\xD2\xD7\xCA\xC1\xCF\xA1\xA3\xD2\xAA\xBB\xD6\xB8\xB4\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_INFO_RESTORE
static_assert(zhGameText[115] == "\xD2\xAA\xB7\xB5\xBB\xD8\xD6\xF7\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_INFO_RETURN
static_assert(zhGameText[116] == "\xD2\xAA\xB1\xA3\xB4\xE6\xB1\xBE\xB3\xA1\xC2\xBC\xCF\xF1\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_REPLAYSAVE
static_assert(zhGameText[117] == "\xD2\xAA\xCF\xC2\xD4\xD8\xB8\xC3\xCD\xE6\xBC\xD2\xB5\xC4\xC2\xBC\xCF\xF1\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_REPLAYDOWNLOAD
static_assert(zhGameText[118] == "\xD2\xAA\xC0\xEB\xBF\xAA\xB7\xBF\xBC\xE4\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_OUTROOM
static_assert(zhGameText[119] == "\xD2\xAA\xBD\xE2\xC9\xA2\xB7\xBF\xBC\xE4\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_OUTROOMFORHOST
static_assert(zhGameText[120] == "\xD2\xAA\xBD\xAB\xD5\xE2\xCE\xBB\xB3\xC9\xD4\xB1\xD2\xC6\xB3\xF6\xB7\xBF\xBC\xE4\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_KICK
static_assert(zhGameText[121] == "\xD2\xAA\xBF\xAA\xCA\xBC\xD4\xDA\xD1\xB5\xC1\xB7\xD6\xD0\xB5\xC8\xB4\xFD\xB6\xD4\xD5\xBD\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_TRAININGWAIT
static_assert(zhGameText[122] == "\xD3\xD0\xCD\xE6\xBC\xD2\xBC\xD3\xC8\xEB\xA3\xAC\xC7\xEB\xB7\xB5\xBB\xD8\xB7\xBF\xBC\xE4\xA1\xA3"); // NET_MESSAGE_PLAYERCOMING
static_assert(zhGameText[123] == "\xC3\xBB\xD3\xD0\xD5\xD2\xB5\xBD\xB7\xBF\xBC\xE4\xA1\xA3"); // NET_MESSAGE_ROOMZERO
static_assert(zhGameText[124] == "\xBD\xAB\xD6\xD0\xB6\xCF\xB5\xB1\xC7\xB0\xD3\xCE\xCF\xB7\xA3\xAC\xC7\xB0\xCD\xF9\xCA\xDC\xD1\xFB\xB7\xBF\xBC\xE4\xA1\xA3\x5C\x6E\xB5\xB1\xC7\xB0\xBD\xF8\xB6\xC8\xB2\xBB\xBB\xE1\xB1\xA3\xB4\xE6\xA1\xA3"); // NET_MESSAGE_INVITE
static_assert(zhGameText[125] == "\xD5\xFD\xD4\xDA\xB4\xA6\xC0\xED\xC6\xE4\xCB\xFB\xB2\xD9\xD7\xF7\xA3\xAC\xD4\xDD\xCA\xB1\xCE\xDE\xB7\xA8\xBD\xD3\xCA\xDC\xD1\xFB\xC7\xEB\xA1\xA3"); // NET_MESSAGE_INVITE_ERROR
static_assert(zhGameText[126] == "\xD2\xD1\xBC\xD3\xC8\xEB\xD2\xBB\xB8\xF6\xB7\xBF\xBC\xE4\xA3\xAC\xD4\xDD\xCA\xB1\xCE\xDE\xB7\xA8\xBD\xD3\xCA\xDC\xD1\xFB\xC7\xEB\xA1\xA3"); // NET_MESSAGE_INVITE_SESSIONDOING
static_assert(zhGameText[127] == "\xCE\xDE\xB7\xA8\xB8\xFC\xD0\xC2\xCD\xE6\xBC\xD2\xD7\xCA\xC1\xCF\xA1\xA3"); // NET_MESSAGE_ERROR_INFOUPDATE
static_assert(zhGameText[128] == "\xD2\xAA\xD6\xD8\xCA\xD4\xC2\xF0\xA3\xBF"); // NET_MESSAGE_SCOREUP_ASK_RETRY
static_assert(zhGameText[129] == "\xD2\xAA\xC9\xCF\xB4\xAB\xCB\xF9\xB5\xC3\xB7\xD6\xCA\xFD\xC2\xF0\xA3\xBF\x5C\x6E\xA3\xA8\xBD\xF6\xCB\xA2\xD0\xC2\xB8\xF6\xC8\xCB\xD7\xEE\xB8\xDF\xB7\xD6\xCA\xB1\xA3\xAC\xB3\xC9\xBC\xA8\xB2\xC5\xBB\xE1\xC2\xBC\xC8\xEB\xB7\xFE\xCE\xF1\xC6\xF7\xC5\xC5\xD0\xD0\xB0\xF1\xA1\xA3\xA3\xA9"); // NET_MESSAGE_SCOREUP_UPLOAD
static_assert(zhGameText[130] == "\xD5\xFD\xD4\xDA\xC9\xCF\xB4\xAB\xB7\xD6\xCA\xFD\xA1\xAD\xA1\xAD"); // NET_MESSAGE_SCOREUP_SERVER_ACCESS
static_assert(zhGameText[131] == "\xB7\xD6\xCA\xFD\xC9\xCF\xB4\xAB\xCA\xA7\xB0\xDC\xA1\xA3"); // NET_MESSAGE_SCOREUP_ERROR_UPLOAD
static_assert(zhGameText[132] == "\xD5\xFD\xD4\xDA\xB6\xC1\xC8\xA1"); // NET_MESSAGE_RANKING_GET
static_assert(zhGameText[133] == "\xD5\xFD\xD4\xDA\xBC\xEC\xB2\xE9\xD3\xEB\xB6\xD4\xB7\xBD\xB5\xC4\xC1\xAC\xBD\xD3\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2\xA1\xA3"); // NET_MESSAGE_CONNECT_CHECK
static_assert(korGameText[0] == "\xC4\xDE\xBA\xB8\x20\xBC\xF6"); // TRAINING_COMBO
static_assert(korGameText[1] == "\xB4\xEB\xB9\xCC\xC1\xF6"); // TRAINING_DAMAGE
static_assert(korGameText[2] == "\x56\x53\x20\xB4\xEB\xB9\xCC\xC1\xF6"); // TRAINING_VS_DAMAGE
static_assert(korGameText[3] == "\xBA\xB8\xC1\xA4\xC4\xA1"); // TRAINING_HOSEI
static_assert(korGameText[4] == "\xB8\xAE\xB9\xF6\xBD\xBA\x20\xC6\xE4\xB3\xCE\xC6\xBC"); // TRAINING_PENALTY
static_assert(korGameText[5] == "\xC5\xB8\xB0\xDD\x20\xB9\xAB\xC0\xFB\x20\xB9\xDF\xBB\xFD"); // TRAINING_DAGEKI_MUTEKI
static_assert(korGameText[6] == "\xC0\xE2\xB1\xE2\x20\xB9\xAB\xC0\xFB\x20\xB9\xDF\xBB\xFD"); // TRAINING_NAGE_MUTEKI
static_assert(korGameText[7] == "\xC7\xC7\xB0\xDD\x20\xC6\xC7\xC1\xA4\x20\xBE\xF8\xC0\xBD"); // TRAINING_YARARE
static_assert(korGameText[8] == "\xBD\xB4\xC6\xDB\x20\xBE\xC6\xB8\xD3"); // TRAINING_ARMOR
static_assert(korGameText[9] == "\xBD\xB4\xC6\xDB\x20\xBE\xC6\xB8\xD3\x20\xB9\xDF\xBB\xFD"); // TRAINING_ARMOR_ON
static_assert(korGameText[10] == "\xBD\xBD\xB7\xD4\x20\x25\x64\xBF\xA1\x20\xB1\xE2\xB7\xCF\xB5\xC8\x20\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xB5\xA5\xC0\xCC\xC5\xCD\xB8\xA6\x20\xC3\xCA\xB1\xE2\xC8\xAD\xC7\xD5\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // TRAINING_REPLAY_INIT
static_assert(korGameText[11] == "\xBD\xBD\xB7\xD4\x20\x25\x64\xBF\xA1\xB4\xC2\x20\xC0\xCC\xB9\xCC\x20\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xB5\xA5\xC0\xCC\xC5\xCD\xB0\xA1\x20\xB1\xE2\xB7\xCF\xB5\xC7\xBE\xEE\x20\xC0\xD6\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xB5\xA4\xBE\xEE\xBE\xB2\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // TRAINING_REPLAY_WRITE
static_assert(korGameText[12] == "\xC4\xB3\xB8\xAF\xC5\xCD\x20\xBC\xB1\xC5\xC3\x20\xC8\xAD\xB8\xE9\xC0\xB8\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // TRAINING_RETURN_CHARA
static_assert(korGameText[13] == "\xB8\xDE\xC0\xCE\x20\xB8\xDE\xB4\xBA\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // TRAINING_RETURN_MAIN
static_assert(korGameText[14] == "\xB3\xD7\xC6\xAE\xBF\xF6\xC5\xA9\x20\xB4\xEB\xC0\xFC\x20\xB8\xDE\xB4\xBA\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // BATTLE_RETURN_NET
static_assert(korGameText[15] == "\xB8\xDE\xC0\xCE\x20\xB8\xDE\xB4\xBA\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // BATTLE_RETURN_MAIN
static_assert(korGameText[16] == "\xC4\xB3\xB8\xAF\xC5\xCD\x20\xBC\xB1\xC5\xC3\x20\xC8\xAD\xB8\xE9\xC0\xB8\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // BATTLE_RETURN_CHARA
static_assert(korGameText[17] == "\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xC6\xC4\xC0\xCF\x20\xBC\xB1\xC5\xC3\x20\xC8\xAD\xB8\xE9\xC0\xB8\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // BATTLE_RETURN_REPLAY
static_assert(korGameText[18] == "\xB3\xD7\xC6\xAE\xBF\xF6\xC5\xA9\x20\xB8\xDE\xB4\xBA\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // BATTLE_RETURN_RANK
static_assert(korGameText[19] == "\xB9\xE6\xC0\xB8\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // BATTLE_RETURN_PLAYER
static_assert(korGameText[20] == "\xC1\xF6\xBF\xF8\xC7\xCF\xC1\xF6\x20\xBE\xCA\xB4\xC2\x20\xC1\xD6\xBC\xD2\x20\xC6\xD0\xB9\xD0\xB8\xAE\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR1
static_assert(korGameText[21] == "\xBF\xAC\xB0\xE1\x20\xB4\xEB\xBB\xF3\x20\xBE\xD6\xC7\xC3\xB8\xAE\xC4\xC9\xC0\xCC\xBC\xC7\xC0\xBB\x20\xC3\xA3\xC0\xBB\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR2
static_assert(korGameText[22] == "\xBC\xAD\xB9\xF6\xB7\xCE\x20\xB5\xA5\xC0\xCC\xC5\xCD\xB8\xA6\x20\xC0\xFC\xBC\xDB\xC7\xD2\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR3
static_assert(korGameText[23] == "\xC0\xAF\xC8\xBF\xC7\xCF\xC1\xF6\x20\xBE\xCA\xC0\xBA\x20\xB9\xF6\xC6\xDB\xB8\xA6\x20\xC0\xFC\xB4\xDE\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR4
static_assert(korGameText[24] == "\xB8\xC5\xB0\xB3\xBA\xAF\xBC\xF6\xB8\xA6\x20\xC0\xCE\xBD\xC4\xC7\xD2\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR5
static_assert(korGameText[25] == "\xBB\xE7\xBF\xEB\xC7\xCF\xB7\xC1\xB4\xC2\x20\xBC\xD2\xC4\xCF\xC0\xCC\x20\xC0\xCC\xB9\xCC\x20\xBB\xE7\xBF\xEB\x20\xC1\xDF\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR6
static_assert(korGameText[26] == "\xBB\xE7\xBF\xEB\x20\xB0\xA1\xB4\xC9\xC7\xD1\x20\xBC\xD2\xC4\xCF\x20\xBC\xF6\xB8\xA6\x20\xC3\xCA\xB0\xFA\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR7
static_assert(korGameText[27] == "\xB8\xDE\xB8\xF0\xB8\xAE\xB0\xA1\x20\xBA\xCE\xC1\xB7\xC7\xD5\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR8
static_assert(korGameText[28] == "\xBF\xAC\xB0\xE1\xB5\xC7\xC1\xF6\x20\xBE\xCA\xC0\xBA\x20\xBC\xD2\xC4\xCF\xC0\xBB\x20\xBB\xE7\xBF\xEB\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR9
static_assert(korGameText[29] == "\xBD\xC3\xB0\xA3\x20\xC3\xCA\xB0\xFA\xB0\xA1\x20\xB9\xDF\xBB\xFD\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR10
static_assert(korGameText[30] == "\xC1\xD6\xBC\xD2\xBF\xA1\x20\xC0\xAF\xC8\xBF\xC7\xCF\xC1\xF6\x20\xBE\xCA\xC0\xBA\x20\xBA\xCE\xBA\xD0\xC0\xCC\x20\xC0\xD6\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR11
static_assert(korGameText[31] == "\xBF\xAC\xB0\xE1\xC0\xCC\x20\xC1\xDF\xB4\xDC\xB5\xC7\xBE\xFA\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR12
static_assert(korGameText[32] == "\xBE\xCB\x20\xBC\xF6\x20\xBE\xF8\xB4\xC2\x20\xBF\xC0\xB7\xF9\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // NETWORK_ERROR13
static_assert(korGameText[33] == "\xC5\xD8\xBD\xBA\xC6\xAE\x20\xC6\xC4\xC0\xCF\xC0\xBB\x20\xBA\xD2\xB7\xAF\xBF\xC0\xC1\xF6\x20\xB8\xF8\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // SCRIPT_ERROR
static_assert(korGameText[34] == "\xBD\xBA\xB7\xB9\xB5\xE5\x20\xBB\xFD\xBC\xBA\xBF\xA1\x20\xBD\xC7\xC6\xD0\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // CHARADATA_ERROR
static_assert(korGameText[35] == "\xB7\xB9\xB9\xF6\x20\xC0\xA7\x20\xB9\xE6\xC7\xE2\xC0\xB8\xB7\xCE\x20\xBB\xE7\xBF\xEB\xC7\xCF\xB4\xC2\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // KEYCONFIG_UP
static_assert(korGameText[36] == "\xB7\xB9\xB9\xF6\x20\xBE\xC6\xB7\xA1\x20\xB9\xE6\xC7\xE2\xC0\xB8\xB7\xCE\x20\xBB\xE7\xBF\xEB\xC7\xCF\xB4\xC2\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // KEYCONFIG_DOWN
static_assert(korGameText[37] == "\xB7\xB9\xB9\xF6\x20\xBF\xDE\xC2\xCA\x20\xB9\xE6\xC7\xE2\xC0\xB8\xB7\xCE\x20\xBB\xE7\xBF\xEB\xC7\xCF\xB4\xC2\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // KEYCONFIG_LEFT
static_assert(korGameText[38] == "\xB7\xB9\xB9\xF6\x20\xBF\xC0\xB8\xA5\xC2\xCA\x20\xB9\xE6\xC7\xE2\xC0\xB8\xB7\xCE\x20\xBB\xE7\xBF\xEB\xC7\xCF\xB4\xC2\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // KEYCONFIG_RIGHT
static_assert(korGameText[39] == "\xB8\xDE\xB4\xBA\xB8\xA6\x20\xC8\xA3\xC3\xE2\xC7\xCF\xB0\xC5\xB3\xAA\x20\xC0\xCF\xBD\xC3\x20\xC1\xA4\xC1\xF6\xC7\xCF\xB4\xC2\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // KEYCONFIG_PAUSE
static_assert(korGameText[40] == "\xB8\xDE\xB4\xBA\x20\xB5\xEE\xC0\xC7\x20\xC8\xAE\xC0\xCE\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xA1\xD8\x41\x20\xB9\xF6\xC6\xB0\xB0\xFA\x20\xB0\xB0\xC0\xBA\x20\xB9\xF6\xC6\xB0\xC0\xB8\xB7\xCE\x20\xBC\xB3\xC1\xA4\xC7\xCF\xB4\xC2\x20\xB0\xCD\xC0\xBB\x20\xB1\xC7\xC0\xE5\xC7\xD5\xB4\xCF\xB4\xD9\x2E"); // KEYCONFIG_ENTER
static_assert(korGameText[41] == "\xB8\xDE\xB4\xBA\x20\xB5\xEE\xC0\xC7\x20\xC3\xEB\xBC\xD2\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xA1\xD8\x42\x20\xB9\xF6\xC6\xB0\xB0\xFA\x20\xB0\xB0\xC0\xBA\x20\xB9\xF6\xC6\xB0\xC0\xB8\xB7\xCE\x20\xBC\xB3\xC1\xA4\xC7\xCF\xB4\xC2\x20\xB0\xCD\xC0\xBB\x20\xB1\xC7\xC0\xE5\xC7\xD5\xB4\xCF\xB4\xD9\x2E"); // KEYCONFIG_CANCEL
static_assert(korGameText[42] == "\xA1\xB8\xBE\xE0\xB0\xF8\xB0\xDD\xA1\xB9\xBF\xA1\x20\xBB\xE7\xBF\xEB\xC7\xCF\xB4\xC2\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // KEYCONFIG_A
static_assert(korGameText[43] == "\xA1\xB8\xC1\xDF\xB0\xF8\xB0\xDD\xA1\xB9\xBF\xA1\x20\xBB\xE7\xBF\xEB\xC7\xCF\xB4\xC2\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // KEYCONFIG_B
static_assert(korGameText[44] == "\xA1\xB8\xB0\xAD\xB0\xF8\xB0\xDD\xA1\xB9\xBF\xA1\x20\xBB\xE7\xBF\xEB\xC7\xCF\xB4\xC2\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // KEYCONFIG_C
static_assert(korGameText[45] == "\xA1\xB8\xBD\xC7\xB5\xE5\xA1\xB9\xBF\xA1\x20\xBB\xE7\xBF\xEB\xC7\xCF\xB4\xC2\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // KEYCONFIG_D
static_assert(korGameText[46] == "\xA1\xB8\xC4\xFC\x20\xBE\xD7\xBC\xC7\xA1\xB9\xBF\xA1\x20\xBB\xE7\xBF\xEB\xC7\xCF\xB4\xC2\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // KEYCONFIG_QA
static_assert(korGameText[47] == "\xC6\xE3\xBC\xC7\x20\xB9\xF6\xC6\xB0\x20\x31\xC0\xD4\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xA1\xD8\xBC\xB3\xC1\xA4\xC7\xCF\xC1\xF6\x20\xBE\xCA\xBE\xC6\xB5\xB5\x20\xC7\xC3\xB7\xB9\xC0\xCC\xBF\xA1\xB4\xC2\x20\xC1\xF6\xC0\xE5\xC0\xCC\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xA1\xD8\xB4\xD9\xB8\xA5\x20\xB9\xF6\xC6\xB0\xB0\xFA\x20\xC1\xDF\xBA\xB9\x20\xC7\xD2\xB4\xE7\xC7\xCF\xC1\xF6\x20\xBE\xCA\xB5\xB5\xB7\xCF\x20\xC1\xD6\xC0\xC7\xC7\xD8\x20\xC1\xD6\xBC\xBC\xBF\xE4\x2E"); // KEYCONFIG_FC1
static_assert(korGameText[48] == "\xC6\xE3\xBC\xC7\x20\xB9\xF6\xC6\xB0\x20\x32\xC0\xD4\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xA1\xD8\xBC\xB3\xC1\xA4\xC7\xCF\xC1\xF6\x20\xBE\xCA\xBE\xC6\xB5\xB5\x20\xC7\xC3\xB7\xB9\xC0\xCC\xBF\xA1\xB4\xC2\x20\xC1\xF6\xC0\xE5\xC0\xCC\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xA1\xD8\xB4\xD9\xB8\xA5\x20\xB9\xF6\xC6\xB0\xB0\xFA\x20\xC1\xDF\xBA\xB9\x20\xC7\xD2\xB4\xE7\xC7\xCF\xC1\xF6\x20\xBE\xCA\xB5\xB5\xB7\xCF\x20\xC1\xD6\xC0\xC7\xC7\xD8\x20\xC1\xD6\xBC\xBC\xBF\xE4\x2E"); // KEYCONFIG_FC2
static_assert(korGameText[49] == "\x41\x20\xB9\xF6\xC6\xB0\xB0\xFA\x20\x42\x20\xB9\xF6\xC6\xB0\xC0\xBB\x20\xB5\xBF\xBD\xC3\xBF\xA1\x20\xB4\xA9\xB8\xA3\xB4\xC2\x20\xB5\xBF\xC0\xDB\xC0\xBB\x20\xBC\xF6\xC7\xE0\xC7\xCF\xB4\xC2\x20\xB9\xF6\xC6\xB0\xC0\xD4\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xA1\xD8\xBC\xB3\xC1\xA4\xC7\xCF\xC1\xF6\x20\xBE\xCA\xBE\xC6\xB5\xB5\x20\xC7\xC3\xB7\xB9\xC0\xCC\xBF\xA1\xB4\xC2\x20\xC1\xF6\xC0\xE5\xC0\xCC\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xA1\xD8\xB4\xD9\xB8\xA5\x20\xB9\xF6\xC6\xB0\xB0\xFA\x20\xC1\xDF\xBA\xB9\x20\xC7\xD2\xB4\xE7\xC7\xCF\xC1\xF6\x20\xBE\xCA\xB5\xB5\xB7\xCF\x20\xC1\xD6\xC0\xC7\xC7\xD8\x20\xC1\xD6\xBC\xBC\xBF\xE4\x2E"); // KEYCONFIG_EX
static_assert(korGameText[50] == "\xB6\xF3\xC0\xCC\xBC\xB1\xBD\xBA\x20\x49\x44\x20\xBF\xC0\xB7\xF9"); // LICENSE_ERROR
static_assert(korGameText[51] == "\xB6\xF3\xC0\xCC\xBC\xB1\xBD\xBA\x20\x49\x44\xB8\xA6\x20\xBA\xD2\xB7\xAF\xBF\xC0\xC1\xF6\x20\xB8\xF8\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xB0\xD4\xC0\xD3\xC0\xBB\x20\xC1\xBE\xB7\xE1\xC7\xD5\xB4\xCF\xB4\xD9\x2E"); // LICENSE_ERROR_FINISH
static_assert(korGameText[52] == "\x44\x69\x72\x65\x63\x74\x33\x44\x20\xC3\xCA\xB1\xE2\xC8\xAD\xBF\xA1\x20\xBD\xC7\xC6\xD0\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // STARTUP_ERROR1
static_assert(korGameText[53] == "\xB5\xA5\xC0\xCC\xC5\xCD\x20\xC6\xC4\xC0\xCF\xC0\xBB\x20\xBA\xD2\xB7\xAF\xBF\xC0\xC1\xF6\x20\xB8\xF8\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xB0\xD4\xC0\xD3\xC0\xBB\x20\xB4\xD9\xBD\xC3\x20\xBC\xB3\xC4\xA1\xC7\xD8\x20\xC1\xD6\xBC\xBC\xBF\xE4\x2E"); // STARTUP_ERROR2
static_assert(korGameText[54] == "\x44\x69\x72\x65\x63\x74\x33\x44\x20\xC0\xE5\xC4\xA1\x20\xBB\xFD\xBC\xBA\xBF\xA1\x20\xBD\xC7\xC6\xD0\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // STARTUP_ERROR3
static_assert(korGameText[55] == "\xBA\xBB\x20\xC0\xDB\xC7\xB0\xC0\xBA\x20\x53\x68\x61\x64\x65\x72\x20\x33\x2E\x30\x20\xC0\xCC\xBB\xF3\xC0\xBB\x20\xC1\xF6\xBF\xF8\xC7\xCF\xB4\xC2\x20\xB1\xD7\xB7\xA1\xC7\xC8\x20\xC4\xAB\xB5\xE5\xB0\xA1\x20\xC7\xCA\xBC\xF6\xC0\xD4\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xC0\xCC\x20\xC8\xAD\xB8\xE9\xC0\xCC\x20\xC7\xA5\xBD\xC3\xB5\xC7\xB4\xC2\x20\xB0\xE6\xBF\xEC\x2C\x20\xBB\xE7\xBF\xEB\x20\xC1\xDF\xC0\xCE\x20\x50\x43\xB0\xA1\x20\x53\x68\x61\x64\x65\x72\x20\x33\x2E\x30\x20\xC0\xCC\xBB\xF3\xC0\xBB\x20\xC1\xF6\xBF\xF8\xC7\xCF\xC1\xF6\x20\xBE\xCA\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xB0\xE8\xBC\xD3\x20\xC1\xF8\xC7\xE0\xC7\xCF\xB8\xE9\x20\xC8\xAD\xB8\xE9\x20\xBE\xCF\xC0\xFC\x2C\x20\xB9\xDD\xC5\xF5\xB8\xED\x20\xC7\xA5\xBD\xC3\x20\xBF\xC0\xB7\xF9\x2C\x20\xB0\xD4\xC0\xD3\x20\xB8\xD8\xC3\xE3\x20\xB5\xEE\xC0\xB8\xB7\xCE\x20\xC1\xA4\xBB\xF3\xC0\xFB\xC0\xCE\x20\xC7\xC3\xB7\xB9\xC0\xCC\xB0\xA1\x20\xBE\xEE\xB7\xC6\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x5C\x6E\x28\xBB\xE7\xBF\xEB\x20\xB1\xD7\xB7\xA1\xC7\xC8\x20\xC4\xAB\xB5\xE5\x3A\x20\x25\x73\x29\x5C\x6E\x5C\x6E\xB0\xE8\xBC\xD3\x20\xC1\xF8\xC7\xE0\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // STARTUP_ERROR4
static_assert(korGameText[56] == "\xB1\xD7\xB7\xA1\xC7\xC8\x20\xC4\xAB\xB5\xE5\x20\xC8\xAE\xC0\xCE\x20\xC8\xAD\xB8\xE9"); // STARTUP_ERROR5
static_assert(korGameText[57] == "\xB4\xEB\xC0\xFC\x20\xBD\xC3\xB0\xA3\xC0\xCC\x20\xB3\xCA\xB9\xAB\x20\xB1\xE6\xBE\xEE\x20\xC0\xCC\x20\xB4\xEB\xC0\xFC\xC0\xC7\x20\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\xB8\xA6\x20\xC0\xFA\xC0\xE5\xC7\xD2\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // WINNERDEMO_MENU1
static_assert(korGameText[58] == "\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xB5\xA5\xC0\xCC\xC5\xCD\x20\xA1\xB8\x25\x73\xA1\xB9\xC0\xBB\x28\xB8\xA6\x29\x20\xC0\xFA\xC0\xE5\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // WINNERDEMO_MENU2
static_assert(korGameText[59] == "\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xB5\xA5\xC0\xCC\xC5\xCD\xB8\xA6\x20\xC0\xFA\xC0\xE5\xC7\xCF\xC1\xF6\x20\xB8\xF8\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // WINNERDEMO_MENU3
static_assert(korGameText[60] == "\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xB5\xA5\xC0\xCC\xC5\xCD\xB4\xC2\x20\xA1\xB8\x25\x73\xA1\xB9\xBF\xA1\x20\xC0\xFA\xC0\xE5\xB5\xC7\xBE\xEE\x20\xC0\xD6\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // WINNERDEMO_MENU4
static_assert(korGameText[61] == "\xB4\xEB\xC0\xFC\xC0\xBB\x20\xC1\xBE\xB7\xE1\xC7\xCF\xB0\xED\x20\xB3\xD7\xC6\xAE\xBF\xF6\xC5\xA9\x20\xB4\xEB\xC0\xFC\x20\xB8\xDE\xB4\xBA\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // WINNERDEMO_MENU5
static_assert(korGameText[62] == "\xB3\xD7\xC6\xAE\xBF\xF6\xC5\xA9\x20\xB4\xEB\xC0\xFC\x20\xB8\xDE\xB4\xBA\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // WINNERDEMO_MENU6
static_assert(korGameText[63] == "\xB8\xDE\xC0\xCE\x20\xB8\xDE\xB4\xBA\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // CHARASELECT_RETURN_MAIN
static_assert(korGameText[64] == "\xC5\xB8\xC0\xCC\xC6\xB2\x20\xC8\xAD\xB8\xE9\xC0\xB8\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // GAMEMENU_RETURN_TITLE
static_assert(korGameText[65] == "\xB0\xD4\xC0\xD3\xC0\xBB\x20\xC1\xBE\xB7\xE1\xC7\xD5\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // GAMEMENU_RETURN_END
static_assert(korGameText[66] == "\xC5\xB0\xB8\xA6\x20\xC0\xD4\xB7\xC2\xC7\xD8\x20\xC1\xD6\xBC\xBC\xBF\xE4"); // KEYSETTING_PRESS_KEY
static_assert(korGameText[67] == "\x5C\x40\x43\x4F\x4C\x4F\x52\x40\x3C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x2C\x30\x3E\xB0\xA1\xB0\xA1\x5C\x40\x43\x4F\x4C\x4F\x52\x40\x3C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x3E\xC5\xB0\xB8\xA6\x20\xC0\xD4\xB7\xC2\xC7\xD8\x20\xC1\xD6\xBC\xBC\xBF\xE4\x5C\x6E\xA1\xB8\x42\x41\x43\x4B\x20\xB9\xF6\xC6\xB0\xA1\xB9\xC0\xB8\xB7\xCE\x20\xC7\xD2\xB4\xE7\x20\xC7\xD8\xC1\xA6"); // KEYSETTING_PRESS_BUTTON
static_assert(korGameText[68] == "\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xC6\xC4\xC0\xCF\xC0\xBB\x20\xBB\xE8\xC1\xA6\xC7\xD5\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // REPLAYLIST_DELETE
static_assert(korGameText[69] == "\xC8\xAE\xC0\xCE\x3A\x20\xC0\xE7\xBB\xFD\x20\x20\xC3\xEB\xBC\xD2\x3A\x20\xB5\xB9\xBE\xC6\xB0\xA1\xB1\xE2\x20\x20\x53\x54\x41\x52\x54\x3A\x20\xBB\xE8\xC1\xA6"); // REPLAYLIST_GUIDE
static_assert(korGameText[70] == "\xC3\xCA\xB1\xE2\xC8\xAD\x20\xC1\xDF"); // NET_MESSAGE_INIT
static_assert(korGameText[71] == "\xB4\xD9\xBF\xEE\xB7\xCE\xB5\xE5\x20\xC1\xDF"); // NET_MESSAGE_INITDOWNLOAD
static_assert(korGameText[72] == "\xBE\xF7\xB7\xCE\xB5\xE5\x20\xC1\xDF"); // NET_MESSAGE_INITUPLOAD
static_assert(korGameText[73] == "\xB0\xCB\xBB\xF6\x20\xC1\xDF"); // NET_MESSAGE_SEARCH
static_assert(korGameText[74] == "\xC5\xEB\xBD\xC5\x20\xBC\xD3\xB5\xB5\x20\xC3\xF8\xC1\xA4\x20\xC1\xDF"); // NET_MESSAGE_RTTCHECKING
static_assert(korGameText[75] == "\xBF\xAC\xB0\xE1\x20\xC1\xDF"); // NET_MESSAGE_CONNECT
static_assert(korGameText[76] == "\xB9\xE6\x20\xBB\xFD\xBC\xBA\x20\xC1\xDF"); // NET_MESSAGE_CREATE
static_assert(korGameText[77] == "\xB8\xC5\xC4\xAA\x20\xC1\xDF"); // NET_MESSAGE_MATCHING
static_assert(korGameText[78] == "\xC3\xEB\xBC\xD2\x20\xC1\xDF"); // NET_MESSAGE_CANCEL
static_assert(korGameText[79] == "\xB5\xBF\xB1\xE2\xC8\xAD\x20\xC1\xDF"); // NET_MESSAGE_SYNC
static_assert(korGameText[80] == "\xC5\xEB\xBD\xC5\x20\xC1\xDF"); // NET_MESSAGE_SERVERCONNECT
static_assert(korGameText[81] == "\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xBE\xF7\xB7\xCE\xB5\xE5\x20\xC1\xDF"); // NET_MESSAGE_REPLAYUPLOADING
static_assert(korGameText[82] == "\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xB4\xD9\xBF\xEE\xB7\xCE\xB5\xE5\x20\xC1\xDF"); // NET_MESSAGE_REPLAYDOWNLOADING
static_assert(korGameText[83] == "\xB4\xEB\xC0\xFC\x20\xBB\xF3\xB4\xEB\xB8\xA6\x20\xC3\xA3\xBE\xD2\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_MATCHING_SUCCESS
static_assert(korGameText[84] == "\xB3\xD7\xC6\xAE\xBF\xF6\xC5\xA9\x20\xC3\xCA\xB1\xE2\xC8\xAD\xBF\xA1\x20\xBD\xC7\xC6\xD0\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_INIT
static_assert(korGameText[85] == "\x53\x74\x65\x61\x6D\x20\xBC\xAD\xB9\xF6\xBF\xCD\xC0\xC7\x20\xBF\xAC\xB0\xE1\xC0\xCC\x20\xB2\xF7\xBE\xEE\xC1\xB3\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xB8\xDE\xC0\xCE\x20\xB8\xDE\xB4\xBA\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_DISCONNECT
static_assert(korGameText[86] == "\xB0\xE8\xC1\xA4\xBF\xA1\x20\xC0\xDA\xB3\xE0\x20\xBA\xB8\xC8\xA3\x20\xB1\xE2\xB4\xC9\xC0\xCC\x20\xBC\xB3\xC1\xA4\xB5\xC7\xBE\xEE\x20\xC0\xD6\xBE\xEE\x5C\x6E\xBF\xC2\xB6\xF3\xC0\xCE\x20\xBC\xAD\xBA\xF1\xBD\xBA\xB8\xA6\x20\xC0\xCC\xBF\xEB\xC7\xD2\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_RATING_AGE
static_assert(korGameText[87] == "\xB9\xE6\x20\xBB\xFD\xBC\xBA\x20\xC1\xDF\x20\xBF\xC0\xB7\xF9\xB0\xA1\x20\xB9\xDF\xBB\xFD\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_CREATE
static_assert(korGameText[88] == "\xB9\xE6\x20\xC0\xCC\xB8\xA7\xC0\xCC\x20\xBA\xCE\xC0\xFB\xC0\xFD\xC7\xD5\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_SESSIONNAME
static_assert(korGameText[89] == "\xB8\xC5\xC4\xAA\xBF\xA1\x20\xBD\xC7\xC6\xD0\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_MATCHING
static_assert(korGameText[90] == "\xB9\xE6\x20\xB0\xCB\xBB\xF6\x20\xC1\xDF\x20\xBF\xC0\xB7\xF9\xB0\xA1\x20\xB9\xDF\xBB\xFD\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_SEARCH
static_assert(korGameText[91] == "\xC5\xEB\xBD\xC5\x20\xBC\xD3\xB5\xB5\x20\xC1\xA6\xC7\xD1\xC0\xB8\xB7\xCE\x20\xC0\xCE\xC7\xD8\x20\xC0\xD4\xC0\xE5\xC7\xD2\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_RTTFILTER
static_assert(korGameText[92] == "\xB9\xE6\x20\xBF\xAC\xB0\xE1\xBF\xA1\x20\xBD\xC7\xC6\xD0\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_CONNECT
static_assert(korGameText[93] == "\xB9\xE6\xC0\xCC\x20\xB0\xA1\xB5\xE6\x20\xC3\xA1\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_OVER
static_assert(korGameText[94] == "\xB0\xD4\xC0\xD3\x20\xB9\xF6\xC0\xFC\xC0\xCC\x20\xC0\xCF\xC4\xA1\xC7\xCF\xC1\xF6\x20\xBE\xCA\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xBF\xAC\xB0\xE1\xBF\xA1\x20\xBD\xC7\xC6\xD0\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_VERSION
static_assert(korGameText[95] == "\xB9\xF6\xC0\xFC\x20\xC1\xA4\xBA\xB8\xB0\xA1\x20\xC0\xCF\xC4\xA1\xC7\xCF\xC1\xF6\x20\xBE\xCA\xBE\xC6\x20\xC0\xCC\x20\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\xB4\xC2\x20\xC0\xE7\xBB\xFD\xC7\xD2\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_REPLAYVERSION
static_assert(korGameText[96] == "\xC5\xEB\xBD\xC5\xC0\xCC\x20\xB2\xF7\xBE\xEE\xC1\xB3\xB0\xC5\xB3\xAA\x20\xB4\xEB\xC0\xFC\x20\xBB\xF3\xB4\xEB\xB7\xCE\xBA\xCE\xC5\xCD\x20\xC0\xC0\xB4\xE4\xC0\xCC\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_RANKMATCH_LOSTBATTELER
static_assert(korGameText[97] == "\xB4\xEB\xC0\xFC\x20\xC1\xDF\xC0\xCE\x20\xC7\xC3\xB7\xB9\xC0\xCC\xBE\xEE\xBF\xCD\xC0\xC7\x20\xBF\xAC\xB0\xE1\xC0\xCC\x20\xB2\xF7\xBE\xEE\xC1\xB3\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_RANKMATCH_LEAVEBATTELER
static_assert(korGameText[98] == "\xC5\xEB\xBD\xC5\xC0\xCC\x20\xB2\xF7\xBE\xEE\xC1\xB3\xB0\xC5\xB3\xAA\x20\xB9\xE6\xC0\xE5\xC0\xB8\xB7\xCE\xBA\xCE\xC5\xCD\x20\xC0\xC0\xB4\xE4\xC0\xCC\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_HOSTLOST
static_assert(korGameText[99] == "\xB9\xE6\xC0\xE5\xBF\xA1\x20\xC0\xC7\xC7\xD8\x20\xC5\xF0\xC0\xE5\xB4\xE7\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_KICKED
static_assert(korGameText[100] == "\xB9\xE6\xC0\xCC\x20\xC7\xD8\xBB\xEA\xB5\xC7\xBE\xFA\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_BREAKUP
static_assert(korGameText[101] == "\xB4\xEB\xC0\xFC\x20\xC1\xDF\xC0\xCE\x20\xC7\xC3\xB7\xB9\xC0\xCC\xBE\xEE\xBF\xCD\xC0\xC7\x20\xBF\xAC\xB0\xE1\xC0\xCC\x20\xB2\xF7\xBE\xEE\xC1\xB3\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_LEAVEBATTELER
static_assert(korGameText[102] == "\xC5\xEB\xBD\xC5\x20\xC1\xF6\xBF\xAC\xC0\xB8\xB7\xCE\x20\xC0\xCE\xC7\xD8\x20\xC8\xA3\xBD\xBA\xC6\xAE\xBF\xCD\xC0\xC7\x20\xBF\xAC\xB0\xE1\xC0\xCC\x20\xB2\xF7\xBE\xEE\xC1\xB3\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xB0\xFC\xC0\xFC\xC0\xBB\x20\xB0\xE8\xBC\xD3\xC7\xD2\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xB3\xD7\xC6\xAE\xBF\xF6\xC5\xA9\x20\xB8\xDE\xB4\xBA\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_SPECTATE_OVER
static_assert(korGameText[103] == "\xC7\xC3\xB7\xB9\xC0\xCC\xBE\xEE\xC0\xC7\x20\xB7\xCE\xB1\xD7\xC0\xCE\x20\xBB\xF3\xC5\xC2\xB0\xA1\x20\xBA\xAF\xB0\xE6\xB5\xC7\xBE\xFA\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xC5\xB8\xC0\xCC\xC6\xB2\x20\xC8\xAD\xB8\xE9\xC0\xB8\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_SIGNCHANGE
static_assert(korGameText[104] == "\xB7\xA9\xC5\xB7\x20\xC1\xA4\xBA\xB8\xB8\xA6\x20\xBA\xD2\xB7\xAF\xBF\xC0\xC1\xF6\x20\xB8\xF8\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_WEEKRANK
static_assert(korGameText[105] == "\x53\x74\x65\x61\x6D\x20\xC5\xAC\xB6\xF3\xBF\xEC\xB5\xE5\x20\xB1\xE2\xB4\xC9\xC0\xCC\x20\xC8\xB0\xBC\xBA\xC8\xAD\xB5\xC7\xBE\xEE\x20\xC0\xD6\xC1\xF6\x20\xBE\xCA\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_CLOUD_ERROR_00
static_assert(korGameText[106] == "\x53\x74\x65\x61\x6D\x20\xC5\xAC\xB6\xF3\xBF\xEC\xB5\xE5\x20\xB1\xE2\xB4\xC9\xC0\xCC\x20\xC8\xB0\xBC\xBA\xC8\xAD\xB5\xC7\xBE\xEE\x20\xC0\xD6\xC1\xF6\x20\xBE\xCA\xC0\xBA\x20\xBB\xE7\xBF\xEB\xC0\xDA\xC0\xD4\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_CLOUD_ERROR_01
static_assert(korGameText[107] == "\xB5\xB5\xC1\xDF\xBF\xA1\x20\xC5\xAC\xB6\xF3\xBF\xEC\xB5\xE5\x20\xB1\xE2\xB4\xC9\x20\xBC\xB3\xC1\xA4\xC0\xBB\x20\xBA\xAF\xB0\xE6\xC7\xD1\x20\xB0\xE6\xBF\xEC\x5C\x6E\xB3\xD7\xC6\xAE\xBF\xF6\xC5\xA9\x20\xB8\xF0\xB5\xE5\xBF\xA1\x20\xB4\xD9\xBD\xC3\x20\xC1\xA2\xBC\xD3\xC7\xD8\x20\xC1\xD6\xBC\xBC\xBF\xE4\x2E"); // NET_MESSAGE_CLOUD
static_assert(korGameText[108] == "\xBC\xB3\xC1\xA4\xBF\xA1\xBC\xAD\x20\x53\x74\x65\x61\x6D\x20\xC5\xAC\xB6\xF3\xBF\xEC\xB5\xE5\xB8\xA6\x20\xC8\xB0\xBC\xBA\xC8\xAD\xC7\xD8\x20\xC1\xD6\xBC\xBC\xBF\xE4\x2E"); // NET_MESSAGE_RANK_CLOUD
static_assert(korGameText[109] == "\xBC\xB3\xC1\xA4\xBF\xA1\xBC\xAD\x20\x53\x74\x65\x61\x6D\x20\xC5\xAC\xB6\xF3\xBF\xEC\xB5\xE5\xB8\xA6\x20\xC8\xB0\xBC\xBA\xC8\xAD\xC7\xCF\xB4\xC2\x20\xB0\xCD\xC0\xBB\x20\xB1\xC7\xC0\xE5\xC7\xD5\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_PLAYER_CLOUD
static_assert(korGameText[110] == "\xBC\xB3\xC1\xA4\xBF\xA1\xBC\xAD\x20\x53\x74\x65\x61\x6D\x20\xC5\xAC\xB6\xF3\xBF\xEC\xB5\xE5\xB0\xA1\x20\xC8\xB0\xBC\xBA\xC8\xAD\xB5\xC7\xBE\xEE\x20\xC0\xD6\xC1\xF6\x20\xBE\xCA\xBE\xC6\x20\xC0\xFC\xC0\xFB\xC0\xBB\x20\xB9\xDD\xBF\xB5\xC7\xCF\xC1\xF6\x20\xB8\xF8\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_RESULT_CLOUD
static_assert(korGameText[111] == "\xC7\xC3\xB7\xB9\xC0\xCC\xBE\xEE\x20\xC1\xA4\xBA\xB8\xB8\xA6\x20\xC3\xA3\xC0\xBB\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xBB\xF5\xB7\xCE\x20\xBB\xFD\xBC\xBA\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // NET_MESSAGE_ASK_INFO_CREATE
static_assert(korGameText[112] == "\xC7\xC3\xB7\xB9\xC0\xCC\xBE\xEE\x20\xC1\xA4\xBA\xB8\xB8\xA6\x20\xBA\xD2\xB7\xAF\xBF\xC0\xC1\xF6\x20\xB8\xF8\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xB4\xD9\xBD\xC3\x20\xBD\xC3\xB5\xB5\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // NET_MESSAGE_ASK_INFO_RETRY
static_assert(korGameText[113] == "\xBB\xF5\xB7\xCE\x20\xBB\xFD\xBC\xBA\xC7\xCF\xB8\xE9\x20\xB1\xE2\xC1\xB8\x20\xC7\xC3\xB7\xB9\xC0\xCC\xBE\xEE\x20\xC1\xA4\xBA\xB8\xB0\xA1\x20\xC3\xCA\xB1\xE2\xC8\xAD\xB5\xCB\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // NET_MESSAGE_ASK_INFO_RECREATE
static_assert(korGameText[114] == "\xBC\xAD\xB9\xF6\xBF\xA1\x20\xC7\xC3\xB7\xB9\xC0\xCC\xBE\xEE\x20\xC1\xA4\xBA\xB8\xB0\xA1\x20\xC1\xB8\xC0\xE7\xC7\xD5\xB4\xCF\xB4\xD9\x2E\x20\xBA\xB9\xBF\xF8\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // NET_MESSAGE_ASK_INFO_RESTORE
static_assert(korGameText[115] == "\xB8\xDE\xC0\xCE\x20\xB8\xDE\xB4\xBA\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // NET_MESSAGE_ASK_INFO_RETURN
static_assert(korGameText[116] == "\xB9\xE6\xB1\xDD\x20\xB4\xEB\xC0\xFC\xC0\xC7\x20\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\xB8\xA6\x20\xC0\xFA\xC0\xE5\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // NET_MESSAGE_ASK_REPLAYSAVE
static_assert(korGameText[117] == "\xC0\xCC\x20\xC7\xC3\xB7\xB9\xC0\xCC\xBE\xEE\xC0\xC7\x20\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xB5\xA5\xC0\xCC\xC5\xCD\xB8\xA6\x20\xB4\xD9\xBF\xEE\xB7\xCE\xB5\xE5\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // NET_MESSAGE_ASK_REPLAYDOWNLOAD
static_assert(korGameText[118] == "\xB9\xE6\xBF\xA1\xBC\xAD\x20\xC5\xF0\xC0\xE5\xC7\xD5\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // NET_MESSAGE_ASK_OUTROOM
static_assert(korGameText[119] == "\xB9\xE6\xC0\xBB\x20\xC7\xD8\xBB\xEA\xC7\xD5\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // NET_MESSAGE_ASK_OUTROOMFORHOST
static_assert(korGameText[120] == "\xC0\xCC\x20\xB8\xE2\xB9\xF6\xB8\xA6\x20\xC5\xF0\xC0\xE5\xBD\xC3\xC5\xB0\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // NET_MESSAGE_ASK_KICK
static_assert(korGameText[121] == "\xC6\xAE\xB7\xB9\xC0\xCC\xB4\xD7\x20\xB4\xEB\xB1\xE2\xB8\xA6\x20\xBD\xC3\xC0\xDB\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // NET_MESSAGE_ASK_TRAININGWAIT
static_assert(korGameText[122] == "\xC7\xC3\xB7\xB9\xC0\xCC\xBE\xEE\xB0\xA1\x20\xC0\xD4\xC0\xE5\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xB9\xE6\xC0\xB8\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA1\x20\xC1\xD6\xBC\xBC\xBF\xE4\x2E"); // NET_MESSAGE_PLAYERCOMING
static_assert(korGameText[123] == "\xB9\xE6\xC0\xBB\x20\xC3\xA3\xC0\xBB\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ROOMZERO
static_assert(korGameText[124] == "\xC7\xF6\xC0\xE7\x20\xC1\xF8\xC7\xE0\x20\xC1\xDF\xC0\xCE\x20\xB0\xD4\xC0\xD3\xC0\xBB\x20\xC1\xDF\xB4\xDC\xC7\xCF\xB0\xED\x20\xC3\xCA\xB4\xEB\xB9\xDE\xC0\xBA\x20\xBC\xBC\xBC\xC7\xC0\xB8\xB7\xCE\x20\xC0\xCC\xB5\xBF\xC7\xD5\xB4\xCF\xB4\xD9\x2E\x5C\x6E\xC1\xF8\xC7\xE0\x20\xBB\xF3\xC8\xB2\xC0\xBA\x20\xC0\xFA\xC0\xE5\xB5\xC7\xC1\xF6\x20\xBE\xCA\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_INVITE
static_assert(korGameText[125] == "\xC3\xB3\xB8\xAE\x20\xC1\xDF\xC0\xCC\xB9\xC7\xB7\xCE\x20\xC3\xCA\xB4\xEB\xB8\xA6\x20\xBC\xF6\xB6\xF4\xC7\xD2\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_INVITE_ERROR
static_assert(korGameText[126] == "\xBC\xBC\xBC\xC7\xBF\xA1\x20\xC2\xFC\xB0\xA1\x20\xC1\xDF\xC0\xCC\xB9\xC7\xB7\xCE\x20\xC3\xCA\xB4\xEB\xB8\xA6\x20\xBC\xF6\xB6\xF4\xC7\xD2\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_INVITE_SESSIONDOING
static_assert(korGameText[127] == "\xC7\xC3\xB7\xB9\xC0\xCC\xBE\xEE\x20\xC1\xA4\xBA\xB8\x20\xBE\xF7\xB5\xA5\xC0\xCC\xC6\xAE\xBF\xA1\x20\xBD\xC7\xC6\xD0\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_ERROR_INFOUPDATE
static_assert(korGameText[128] == "\xB4\xD9\xBD\xC3\x20\xBD\xC3\xB5\xB5\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F"); // NET_MESSAGE_SCOREUP_ASK_RETRY
static_assert(korGameText[129] == "\xC8\xB9\xB5\xE6\xC7\xD1\x20\xC1\xA1\xBC\xF6\xB8\xA6\x20\xBE\xF7\xB7\xCE\xB5\xE5\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F\x5C\x6E\x28\xC3\xD6\xB0\xED\x20\xC1\xA1\xBC\xF6\xB8\xA6\x20\xB0\xBB\xBD\xC5\xC7\xD1\x20\xB0\xE6\xBF\xEC\xBF\xA1\xB8\xB8\x20\xBC\xAD\xB9\xF6\x20\xB7\xA9\xC5\xB7\xBF\xA1\x20\xB5\xEE\xB7\xCF\xB5\xCB\xB4\xCF\xB4\xD9\x29"); // NET_MESSAGE_SCOREUP_UPLOAD
static_assert(korGameText[130] == "\xC1\xA1\xBC\xF6\xB8\xA6\x20\xBE\xF7\xB7\xCE\xB5\xE5\xC7\xCF\xB4\xC2\x20\xC1\xDF\xC0\xD4\xB4\xCF\xB4\xD9\x2E\x2E\x2E"); // NET_MESSAGE_SCOREUP_SERVER_ACCESS
static_assert(korGameText[131] == "\xC1\xA1\xBC\xF6\x20\xBE\xF7\xB7\xCE\xB5\xE5\xBF\xA1\x20\xBD\xC7\xC6\xD0\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9\x2E"); // NET_MESSAGE_SCOREUP_ERROR_UPLOAD
static_assert(korGameText[132] == "\xBA\xD2\xB7\xAF\xBF\xC0\xB4\xC2\x20\xC1\xDF"); // NET_MESSAGE_RANKING_GET
static_assert(korGameText[133] == "\xBB\xF3\xB4\xEB\xBF\xCD\xC0\xC7\x20\xC5\xEB\xBD\xC5\x20\xBB\xF3\xC5\xC2\xB8\xA6\x20\xC8\xAE\xC0\xCE\xC7\xCF\xB0\xED\x20\xC0\xD6\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xC0\xE1\xBD\xC3\xB8\xB8\x20\xB1\xE2\xB4\xD9\xB7\xC1\x20\xC1\xD6\xBC\xBC\xBF\xE4"); // NET_MESSAGE_CONNECT_CHECK
static_assert(rusGameText[0] == "\xCA\xEE\xEC\xE1\xEE"); // TRAINING_COMBO
static_assert(rusGameText[1] == "\xD3\xF0\xEE\xED"); // TRAINING_DAMAGE
static_assert(rusGameText[2] == "\x56\x53\x2D\xF3\xF0\xEE\xED"); // TRAINING_VS_DAMAGE
static_assert(rusGameText[3] == "\xCA\xEE\xF0\xF0\xE5\xEA\xF6\xE8\xFF"); // TRAINING_HOSEI
static_assert(rusGameText[4] == "\xD8\xF2\xF0\xE0\xF4\x20\xF0\xE5\xE2\xE5\xF0\xF1\x2D\xE1\xE8\xF2\xE0"); // TRAINING_PENALTY
static_assert(rusGameText[5] == "\xCD\xE5\xF3\xFF\xE7\xE2\xE8\xEC\xEE\xF1\xF2\xFC\x20\xEA\x20\xF3\xE4\xE0\xF0\xE0\xEC"); // TRAINING_DAGEKI_MUTEKI
static_assert(rusGameText[6] == "\xCD\xE5\xF3\xFF\xE7\xE2\xE8\xEC\xEE\xF1\xF2\xFC\x20\xEA\x20\xE1\xF0\xEE\xF1\xEA\xE0\xEC"); // TRAINING_NAGE_MUTEKI
static_assert(rusGameText[7] == "\xCD\xE5\xF2\x20\xE7\xEE\xED\xFB\x20\xF3\xFF\xE7\xE2\xE8\xEC\xEE\xF1\xF2\xE8"); // TRAINING_YARARE
static_assert(rusGameText[8] == "\xD1\xF3\xEF\xE5\xF0\xE1\xF0\xEE\xED\xFF"); // TRAINING_ARMOR
static_assert(rusGameText[9] == "\xC0\xEA\xF2\xE8\xE2\xE8\xF0\xEE\xE2\xE0\xED\xE0\x20\xF1\xF3\xEF\xE5\xF0\xE1\xF0\xEE\xED\xFF"); // TRAINING_ARMOR_ON
static_assert(rusGameText[10] == "\xD1\xE1\xF0\xEE\xF1\xE8\xF2\xFC\x20\xE4\xE0\xED\xED\xFB\xE5\x20\xEF\xEE\xE2\xF2\xEE\xF0\xE0\x20\xE2\x20\xF1\xEB\xEE\xF2\xE5\x20\x25\x64\x3F"); // TRAINING_REPLAY_INIT
static_assert(rusGameText[11] == "\xC2\x20\xF1\xEB\xEE\xF2\xE5\x20\x25\x64\x20\xF3\xE6\xE5\x20\xE5\xF1\xF2\xFC\x20\xE4\xE0\xED\xED\xFB\xE5\x20\xEF\xEE\xE2\xF2\xEE\xF0\xE0\x2E\x20\xCF\xE5\xF0\xE5\xE7\xE0\xEF\xE8\xF1\xE0\xF2\xFC\x20\xE8\xF5\x3F"); // TRAINING_REPLAY_WRITE
static_assert(rusGameText[12] == "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xEA\x20\xE2\xFB\xE1\xEE\xF0\xF3\x20\xEF\xE5\xF0\xF1\xEE\xED\xE0\xE6\xE0\x3F"); // TRAINING_RETURN_CHARA
static_assert(rusGameText[13] == "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xE2\x20\xE3\xEB\xE0\xE2\xED\xEE\xE5\x20\xEC\xE5\xED\xFE\x3F"); // TRAINING_RETURN_MAIN
static_assert(rusGameText[14] == "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xE2\x20\xEC\xE5\xED\xFE\x20\xF1\xE5\xF2\xE5\xE2\xEE\xE9\x20\xE8\xE3\xF0\xFB\x3F"); // BATTLE_RETURN_NET
static_assert(rusGameText[15] == "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xE2\x20\xE3\xEB\xE0\xE2\xED\xEE\xE5\x20\xEC\xE5\xED\xFE\x3F"); // BATTLE_RETURN_MAIN
static_assert(rusGameText[16] == "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xEA\x20\xE2\xFB\xE1\xEE\xF0\xF3\x20\xEF\xE5\xF0\xF1\xEE\xED\xE0\xE6\xE0\x3F"); // BATTLE_RETURN_CHARA
static_assert(rusGameText[17] == "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xEA\x20\xFD\xEA\xF0\xE0\xED\xF3\x20\xE2\xFB\xE1\xEE\xF0\xE0\x20\xEF\xEE\xE2\xF2\xEE\xF0\xE0\x3F"); // BATTLE_RETURN_REPLAY
static_assert(rusGameText[18] == "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xE2\x20\xF1\xE5\xF2\xE5\xE2\xEE\xE5\x20\xEC\xE5\xED\xFE\x3F"); // BATTLE_RETURN_RANK
static_assert(rusGameText[19] == "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xE2\x20\xEA\xEE\xEC\xED\xE0\xF2\xF3\x3F"); // BATTLE_RETURN_PLAYER
static_assert(rusGameText[20] == "\xD1\xE5\xEC\xE5\xE9\xF1\xF2\xE2\xEE\x20\xE0\xE4\xF0\xE5\xF1\xEE\xE2\x20\xED\xE5\x20\xEF\xEE\xE4\xE4\xE5\xF0\xE6\xE8\xE2\xE0\xE5\xF2\xF1\xFF\x2E"); // NETWORK_ERROR1
static_assert(rusGameText[21] == "\xCF\xF0\xE8\xEB\xEE\xE6\xE5\xED\xE8\xE5\x20\xED\xE0\x20\xF3\xE4\xE0\xEB\xB8\xED\xED\xEE\xEC\x20\xF3\xE7\xEB\xE5\x20\xED\xE5\x20\xED\xE0\xE9\xE4\xE5\xED\xEE\x2E"); // NETWORK_ERROR2
static_assert(rusGameText[22] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xEE\xF2\xEF\xF0\xE0\xE2\xE8\xF2\xFC\x20\xE4\xE0\xED\xED\xFB\xE5\x20\xED\xE0\x20\xF1\xE5\xF0\xE2\xE5\xF0\x2E"); // NETWORK_ERROR3
static_assert(rusGameText[23] == "\xCF\xE5\xF0\xE5\xE4\xE0\xED\x20\xED\xE5\xE4\xEE\xEF\xF3\xF1\xF2\xE8\xEC\xFB\xE9\x20\xE1\xF3\xF4\xE5\xF0\x2E"); // NETWORK_ERROR4
static_assert(rusGameText[24] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xF0\xE0\xF1\xEF\xEE\xE7\xED\xE0\xF2\xFC\x20\xEF\xE0\xF0\xE0\xEC\xE5\xF2\xF0\xFB\x2E"); // NETWORK_ERROR5
static_assert(rusGameText[25] == "\xD3\xEA\xE0\xE7\xE0\xED\xED\xFB\xE9\x20\xF1\xEE\xEA\xE5\xF2\x20\xF3\xE6\xE5\x20\xE8\xF1\xEF\xEE\xEB\xFC\xE7\xF3\xE5\xF2\xF1\xFF\x2E"); // NETWORK_ERROR6
static_assert(rusGameText[26] == "\xD1\xEB\xE8\xF8\xEA\xEE\xEC\x20\xEC\xED\xEE\xE3\xEE\x20\xEE\xF2\xEA\xF0\xFB\xF2\xFB\xF5\x20\xF1\xEE\xEA\xE5\xF2\xEE\xE2\x2E"); // NETWORK_ERROR7
static_assert(rusGameText[27] == "\xCD\xE5\xE4\xEE\xF1\xF2\xE0\xF2\xEE\xF7\xED\xEE\x20\xEF\xE0\xEC\xFF\xF2\xE8\x2E"); // NETWORK_ERROR8
static_assert(rusGameText[28] == "\xC8\xF1\xEF\xEE\xEB\xFC\xE7\xEE\xE2\xE0\xED\x20\xED\xE5\xEF\xEE\xE4\xEA\xEB\xFE\xF7\xB8\xED\xED\xFB\xE9\x20\xF1\xEE\xEA\xE5\xF2\x2E"); // NETWORK_ERROR9
static_assert(rusGameText[29] == "\xCF\xF0\xE5\xE2\xFB\xF8\xE5\xED\xEE\x20\xE2\xF0\xE5\xEC\xFF\x20\xEE\xE6\xE8\xE4\xE0\xED\xE8\xFF\x2E"); // NETWORK_ERROR10
static_assert(rusGameText[30] == "\xC2\x20\xE0\xE4\xF0\xE5\xF1\xE5\x20\xF1\xEE\xE4\xE5\xF0\xE6\xE8\xF2\xF1\xFF\x20\xED\xE5\xE4\xEE\xEF\xF3\xF1\xF2\xE8\xEC\xFB\xE9\x20\xF4\xF0\xE0\xE3\xEC\xE5\xED\xF2\x2E"); // NETWORK_ERROR11
static_assert(rusGameText[31] == "\xD1\xEE\xE5\xE4\xE8\xED\xE5\xED\xE8\xE5\x20\xE1\xFB\xEB\xEE\x20\xEF\xF0\xE5\xF0\xE2\xE0\xED\xEE\x2E"); // NETWORK_ERROR12
static_assert(rusGameText[32] == "\xCD\xE5\xE8\xE7\xE2\xE5\xF1\xF2\xED\xE0\xFF\x20\xEE\xF8\xE8\xE1\xEA\xE0\x2E"); // NETWORK_ERROR13
static_assert(rusGameText[33] == "\xD2\xE5\xEA\xF1\xF2\xEE\xE2\xFB\xE9\x20\xF4\xE0\xE9\xEB\x20\xED\xE5\x20\xE7\xE0\xE3\xF0\xF3\xE6\xE5\xED\x2E"); // SCRIPT_ERROR
static_assert(rusGameText[34] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xF1\xEE\xE7\xE4\xE0\xF2\xFC\x20\xEF\xEE\xF2\xEE\xEA\x2E"); // CHARADATA_ERROR
static_assert(rusGameText[35] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xE4\xE2\xE8\xE6\xE5\xED\xE8\xFF\x20\xE2\xE2\xE5\xF0\xF5\x2E"); // KEYCONFIG_UP
static_assert(rusGameText[36] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xE4\xE2\xE8\xE6\xE5\xED\xE8\xFF\x20\xE2\xED\xE8\xE7\x2E"); // KEYCONFIG_DOWN
static_assert(rusGameText[37] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xE4\xE2\xE8\xE6\xE5\xED\xE8\xFF\x20\xE2\xEB\xE5\xE2\xEE\x2E"); // KEYCONFIG_LEFT
static_assert(rusGameText[38] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xE4\xE2\xE8\xE6\xE5\xED\xE8\xFF\x20\xE2\xEF\xF0\xE0\xE2\xEE\x2E"); // KEYCONFIG_RIGHT
static_assert(rusGameText[39] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xE2\xFB\xE7\xEE\xE2\xE0\x20\xEC\xE5\xED\xFE\x20\xE8\x20\xEF\xE0\xF3\xE7\xFB\x2E"); // KEYCONFIG_PAUSE
static_assert(rusGameText[40] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xEF\xEE\xE4\xF2\xE2\xE5\xF0\xE6\xE4\xE5\xED\xE8\xFF\x20\xE2\x20\xEC\xE5\xED\xFE\x2E\x5C\x6E\x2A\xD0\xE5\xEA\xEE\xEC\xE5\xED\xE4\xF3\xE5\xF2\xF1\xFF\x20\xED\xE0\xE7\xED\xE0\xF7\xE8\xF2\xFC\x20\xF2\xF3\x20\xE6\xE5\x20\xEA\xEB\xE0\xE2\xE8\xF8\xF3\x2C\x20\xF7\xF2\xEE\x20\xE8\x20\xE4\xEB\xFF\x20\xEA\xED\xEE\xEF\xEA\xE8\x20\x41\x2E"); // KEYCONFIG_ENTER
static_assert(rusGameText[41] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xEE\xF2\xEC\xE5\xED\xFB\x20\xE2\x20\xEC\xE5\xED\xFE\x2E\x5C\x6E\x2A\xD0\xE5\xEA\xEE\xEC\xE5\xED\xE4\xF3\xE5\xF2\xF1\xFF\x20\xED\xE0\xE7\xED\xE0\xF7\xE8\xF2\xFC\x20\xF2\xF3\x20\xE6\xE5\x20\xEA\xEB\xE0\xE2\xE8\xF8\xF3\x2C\x20\xF7\xF2\xEE\x20\xE8\x20\xE4\xEB\xFF\x20\xEA\xED\xEE\xEF\xEA\xE8\x20\x42\x2E"); // KEYCONFIG_CANCEL
static_assert(rusGameText[42] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xE4\xEB\xFF\x20\xAB\xF1\xEB\xE0\xE1\xEE\xE9\x20\xE0\xF2\xE0\xEA\xE8\xBB\x2E"); // KEYCONFIG_A
static_assert(rusGameText[43] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xE4\xEB\xFF\x20\xAB\xF1\xF0\xE5\xE4\xED\xE5\xE9\x20\xE0\xF2\xE0\xEA\xE8\xBB\x2E"); // KEYCONFIG_B
static_assert(rusGameText[44] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xE4\xEB\xFF\x20\xAB\xF1\xE8\xEB\xFC\xED\xEE\xE9\x20\xE0\xF2\xE0\xEA\xE8\xBB\x2E"); // KEYCONFIG_C
static_assert(rusGameText[45] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xE4\xEB\xFF\x20\xAB\xD9\xE8\xF2\xE0\xBB\x2E"); // KEYCONFIG_D
static_assert(rusGameText[46] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xE4\xEB\xFF\x20\xAB\xE1\xFB\xF1\xF2\xF0\xEE\xE3\xEE\x20\xE4\xE5\xE9\xF1\xF2\xE2\xE8\xFF\xBB\x2E"); // KEYCONFIG_QA
static_assert(rusGameText[47] == "\xD4\xF3\xED\xEA\xF6\xE8\xEE\xED\xE0\xEB\xFC\xED\xE0\xFF\x20\xEA\xED\xEE\xEF\xEA\xE0\x20\x31\x2E\x5C\x6E\x2A\xCE\xF2\xF1\xF3\xF2\xF1\xF2\xE2\xE8\xE5\x20\xED\xE0\xE7\xED\xE0\xF7\xE5\xED\xE8\xFF\x20\xED\xE5\x20\xE2\xEB\xE8\xFF\xE5\xF2\x20\xED\xE0\x20\xE8\xE3\xF0\xF3\x2E\x5C\x6E\x2A\xCD\xE5\x20\xED\xE0\xE7\xED\xE0\xF7\xE0\xE9\xF2\xE5\x20\xE5\xB8\x20\xED\xE0\x20\xF2\xF3\x20\xE6\xE5\x20\xEA\xEB\xE0\xE2\xE8\xF8\xF3\x2C\x20\xF7\xF2\xEE\x20\xE8\x20\xE4\xF0\xF3\xE3\xF3\xFE\x20\xEA\xED\xEE\xEF\xEA\xF3\x2E"); // KEYCONFIG_FC1
static_assert(rusGameText[48] == "\xD4\xF3\xED\xEA\xF6\xE8\xEE\xED\xE0\xEB\xFC\xED\xE0\xFF\x20\xEA\xED\xEE\xEF\xEA\xE0\x20\x32\x2E\x5C\x6E\x2A\xCE\xF2\xF1\xF3\xF2\xF1\xF2\xE2\xE8\xE5\x20\xED\xE0\xE7\xED\xE0\xF7\xE5\xED\xE8\xFF\x20\xED\xE5\x20\xE2\xEB\xE8\xFF\xE5\xF2\x20\xED\xE0\x20\xE8\xE3\xF0\xF3\x2E\x5C\x6E\x2A\xCD\xE5\x20\xED\xE0\xE7\xED\xE0\xF7\xE0\xE9\xF2\xE5\x20\xE5\xB8\x20\xED\xE0\x20\xF2\xF3\x20\xE6\xE5\x20\xEA\xEB\xE0\xE2\xE8\xF8\xF3\x2C\x20\xF7\xF2\xEE\x20\xE8\x20\xE4\xF0\xF3\xE3\xF3\xFE\x20\xEA\xED\xEE\xEF\xEA\xF3\x2E"); // KEYCONFIG_FC2
static_assert(rusGameText[49] == "\xCA\xED\xEE\xEF\xEA\xE0\x20\xEE\xE4\xED\xEE\xE2\xF0\xE5\xEC\xE5\xED\xED\xEE\xE3\xEE\x20\xED\xE0\xE6\xE0\xF2\xE8\xFF\x20\x41\x20\xE8\x20\x42\x2E\x5C\x6E\x2A\xCE\xF2\xF1\xF3\xF2\xF1\xF2\xE2\xE8\xE5\x20\xED\xE0\xE7\xED\xE0\xF7\xE5\xED\xE8\xFF\x20\xED\xE5\x20\xE2\xEB\xE8\xFF\xE5\xF2\x20\xED\xE0\x20\xE8\xE3\xF0\xF3\x2E\x5C\x6E\x2A\xCD\xE5\x20\xED\xE0\xE7\xED\xE0\xF7\xE0\xE9\xF2\xE5\x20\xE5\xB8\x20\xED\xE0\x20\xF2\xF3\x20\xE6\xE5\x20\xEA\xEB\xE0\xE2\xE8\xF8\xF3\x2C\x20\xF7\xF2\xEE\x20\xE8\x20\xE4\xF0\xF3\xE3\xF3\xFE\x20\xEA\xED\xEE\xEF\xEA\xF3\x2E"); // KEYCONFIG_EX
static_assert(rusGameText[50] == "\xCE\xF8\xE8\xE1\xEA\xE0\x20\x49\x44\x20\xEB\xE8\xF6\xE5\xED\xE7\xE8\xE8\x2E"); // LICENSE_ERROR
static_assert(rusGameText[51] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xE7\xE0\xE3\xF0\xF3\xE7\xE8\xF2\xFC\x20\x49\x44\x20\xEB\xE8\xF6\xE5\xED\xE7\xE8\xE8\x2E\x20\xC8\xE3\xF0\xE0\x20\xE1\xF3\xE4\xE5\xF2\x20\xE7\xE0\xEA\xF0\xFB\xF2\xE0\x2E"); // LICENSE_ERROR_FINISH
static_assert(rusGameText[52] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xE8\xED\xE8\xF6\xE8\xE0\xEB\xE8\xE7\xE8\xF0\xEE\xE2\xE0\xF2\xFC\x20\x44\x69\x72\x65\x63\x74\x33\x44\x2E"); // STARTUP_ERROR1
static_assert(rusGameText[53] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xE7\xE0\xE3\xF0\xF3\xE7\xE8\xF2\xFC\x20\xF4\xE0\xE9\xEB\x20\xE4\xE0\xED\xED\xFB\xF5\x2E\x5C\x6E\xCF\xEE\xE6\xE0\xEB\xF3\xE9\xF1\xF2\xE0\x2C\x20\xEF\xE5\xF0\xE5\xF3\xF1\xF2\xE0\xED\xEE\xE2\xE8\xF2\xE5\x20\xE8\xE3\xF0\xF3\x2E"); // STARTUP_ERROR2
static_assert(rusGameText[54] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xF1\xEE\xE7\xE4\xE0\xF2\xFC\x20\xF3\xF1\xF2\xF0\xEE\xE9\xF1\xF2\xE2\xEE\x20\x44\x69\x72\x65\x63\x74\x33\x44\x2E"); // STARTUP_ERROR3
static_assert(rusGameText[55] == "\xC4\xEB\xFF\x20\xFD\xF2\xEE\xE9\x20\xE8\xE3\xF0\xFB\x20\xF2\xF0\xE5\xE1\xF3\xE5\xF2\xF1\xFF\x20\xE2\xE8\xE4\xE5\xEE\xEA\xE0\xF0\xF2\xE0\x20\xF1\x20\xEF\xEE\xE4\xE4\xE5\xF0\xE6\xEA\xEE\xE9\x20\x53\x68\x61\x64\x65\x72\x20\x33\x2E\x30\x20\xE8\xEB\xE8\x20\xE2\xFB\xF8\xE5\x2E\x5C\x6E\xC5\xF1\xEB\xE8\x20\xE2\xFB\x20\xE2\xE8\xE4\xE8\xF2\xE5\x20\xFD\xF2\xEE\x20\xF1\xEE\xEE\xE1\xF9\xE5\xED\xE8\xE5\x2C\x20\xE2\xE0\xF8\x20\xCF\xCA\x20\xED\xE5\x20\xEF\xEE\xE4\xE4\xE5\xF0\xE6\xE8\xE2\xE0\xE5\xF2\x20\x53\x68\x61\x64\x65\x72\x20\x33\x2E\x30\x20\xE8\xEB\xE8\x20\xE2\xFB\xF8\xE5\x2E\x5C\x6E\xCF\xF0\xE8\x20\xEF\xF0\xEE\xE4\xEE\xEB\xE6\xE5\xED\xE8\xE8\x20\xE2\xEE\xE7\xEC\xEE\xE6\xED\xFB\x20\xF7\xB8\xF0\xED\xFB\xE9\x20\xFD\xEA\xF0\xE0\xED\x2C\x20\xEE\xF8\xE8\xE1\xEA\xE8\x20\xEF\xF0\xEE\xE7\xF0\xE0\xF7\xED\xEE\xF1\xF2\xE8\x2C\x20\xE7\xE0\xE2\xE8\xF1\xE0\xED\xE8\xFF\x20\xE8\x20\xE4\xF0\xF3\xE3\xE8\xE5\x20\xF1\xE1\xEE\xE8\x2E\x5C\x6E\x28\xD2\xE5\xEA\xF3\xF9\xE0\xFF\x20\xE2\xE8\xE4\xE5\xEE\xEA\xE0\xF0\xF2\xE0\x3A\x20\x25\x73\x29\x5C\x6E\x5C\x6E\xCF\xF0\xEE\xE4\xEE\xEB\xE6\xE8\xF2\xFC\x20\xE7\xE0\xEF\xF3\xF1\xEA\x3F"); // STARTUP_ERROR4
static_assert(rusGameText[56] == "\xCF\xF0\xEE\xE2\xE5\xF0\xEA\xE0\x20\xE2\xE8\xE4\xE5\xEE\xEA\xE0\xF0\xF2\xFB"); // STARTUP_ERROR5
static_assert(rusGameText[57] == "\xC1\xEE\xE9\x20\xE4\xEB\xE8\xEB\xF1\xFF\x20\xF1\xEB\xE8\xF8\xEA\xEE\xEC\x20\xE4\xEE\xEB\xE3\xEE\x2C\x20\xF1\xEE\xF5\xF0\xE0\xED\xE8\xF2\xFC\x20\xEF\xEE\xE2\xF2\xEE\xF0\x20\xED\xE5\xE2\xEE\xE7\xEC\xEE\xE6\xED\xEE\x2E"); // WINNERDEMO_MENU1
static_assert(rusGameText[58] == "\xC4\xE0\xED\xED\xFB\xE5\x20\xEF\xEE\xE2\xF2\xEE\xF0\xE0\x20\xAB\x25\x73\xBB\x20\xF1\xEE\xF5\xF0\xE0\xED\xE5\xED\xFB\x2E"); // WINNERDEMO_MENU2
static_assert(rusGameText[59] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xF1\xEE\xF5\xF0\xE0\xED\xE8\xF2\xFC\x20\xE4\xE0\xED\xED\xFB\xE5\x20\xEF\xEE\xE2\xF2\xEE\xF0\xE0\x2E"); // WINNERDEMO_MENU3
static_assert(rusGameText[60] == "\xC4\xE0\xED\xED\xFB\xE5\x20\xEF\xEE\xE2\xF2\xEE\xF0\xE0\x20\xF1\xEE\xF5\xF0\xE0\xED\xE5\xED\xFB\x20\xE2\x20\xAB\x25\x73\xBB\x2E"); // WINNERDEMO_MENU4
static_assert(rusGameText[61] == "\xC7\xE0\xE2\xE5\xF0\xF8\xE8\xF2\xFC\x20\xE1\xEE\xE9\x20\xE8\x20\xE2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xE2\x20\xEC\xE5\xED\xFE\x20\xF1\xE5\xF2\xE5\xE2\xEE\xE9\x20\xE8\xE3\xF0\xFB\x3F"); // WINNERDEMO_MENU5
static_assert(rusGameText[62] == "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xE2\x20\xEC\xE5\xED\xFE\x20\xF1\xE5\xF2\xE5\xE2\xEE\xE9\x20\xE8\xE3\xF0\xFB\x3F"); // WINNERDEMO_MENU6
static_assert(rusGameText[63] == "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xE2\x20\xE3\xEB\xE0\xE2\xED\xEE\xE5\x20\xEC\xE5\xED\xFE\x3F"); // CHARASELECT_RETURN_MAIN
static_assert(rusGameText[64] == "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xED\xE0\x20\xF2\xE8\xF2\xF3\xEB\xFC\xED\xFB\xE9\x20\xFD\xEA\xF0\xE0\xED\x3F"); // GAMEMENU_RETURN_TITLE
static_assert(rusGameText[65] == "\xC2\xFB\xE9\xF2\xE8\x20\xE8\xE7\x20\xE8\xE3\xF0\xFB\x3F"); // GAMEMENU_RETURN_END
static_assert(rusGameText[66] == "\xCD\xE0\xE6\xEC\xE8\xF2\xE5\x20\xEB\xFE\xE1\xF3\xFE\x20\xEA\xEB\xE0\xE2\xE8\xF8\xF3"); // KEYSETTING_PRESS_KEY
static_assert(rusGameText[67] == "\x5C\x40\x43\x4F\x4C\x4F\x52\x40\x3C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x2C\x30\x3E\x61\x61\x5C\x40\x43\x4F\x4C\x4F\x52\x40\x3C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x3E\xCD\xE0\xE6\xEC\xE8\xF2\xE5\x20\xEB\xFE\xE1\xF3\xFE\x20\xEA\xEB\xE0\xE2\xE8\xF8\xF3\x5C\x6E\xCA\xED\xEE\xEF\xEA\xE0\x20\x5B\x42\x41\x43\x4B\x5D\x20\x2D\x20\xF1\xED\xFF\xF2\xFC\x20\xED\xE0\xE7\xED\xE0\xF7\xE5\xED\xE8\xE5"); // KEYSETTING_PRESS_BUTTON
static_assert(rusGameText[68] == "\xD3\xE4\xE0\xEB\xE8\xF2\xFC\x20\xF4\xE0\xE9\xEB\x20\xEF\xEE\xE2\xF2\xEE\xF0\xE0\x3F"); // REPLAYLIST_DELETE
static_assert(rusGameText[69] == "\xCF\xEE\xE4\xF2\xE2\x2E\x3A\x20\xC2\xEE\xF1\xEF\xF0\x2E\x20\x20\xCE\xF2\xEC\xE5\xED\xE0\x3A\x20\xCD\xE0\xE7\xE0\xE4\x20\x20\x53\x54\x41\x52\x54\x3A\x20\xD3\xE4\xE0\xEB\xE8\xF2\xFC"); // REPLAYLIST_GUIDE
static_assert(rusGameText[70] == "\xC8\xED\xE8\xF6\xE8\xE0\xEB\xE8\xE7\xE0\xF6\xE8\xFF\x2E\x2E\x2E"); // NET_MESSAGE_INIT
static_assert(rusGameText[71] == "\xC7\xE0\xE3\xF0\xF3\xE7\xEA\xE0\x2E\x2E\x2E"); // NET_MESSAGE_INITDOWNLOAD
static_assert(rusGameText[72] == "\xCE\xF2\xEF\xF0\xE0\xE2\xEA\xE0\x2E\x2E\x2E"); // NET_MESSAGE_INITUPLOAD
static_assert(rusGameText[73] == "\xCF\xEE\xE8\xF1\xEA\x2E\x2E\x2E"); // NET_MESSAGE_SEARCH
static_assert(rusGameText[74] == "\xCF\xF0\xEE\xE2\xE5\xF0\xEA\xE0\x20\xF1\xEA\xEE\xF0\xEE\xF1\xF2\xE8\x20\xF1\xE2\xFF\xE7\xE8\x2E\x2E\x2E"); // NET_MESSAGE_RTTCHECKING
static_assert(rusGameText[75] == "\xCF\xEE\xE4\xEA\xEB\xFE\xF7\xE5\xED\xE8\xE5\x2E\x2E\x2E"); // NET_MESSAGE_CONNECT
static_assert(rusGameText[76] == "\xD1\xEE\xE7\xE4\xE0\xED\xE8\xE5\x20\xEA\xEE\xEC\xED\xE0\xF2\xFB\x2E\x2E\x2E"); // NET_MESSAGE_CREATE
static_assert(rusGameText[77] == "\xCF\xEE\xE4\xE1\xEE\xF0\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xE0\x2E\x2E\x2E"); // NET_MESSAGE_MATCHING
static_assert(rusGameText[78] == "\xCE\xF2\xEC\xE5\xED\xE0\x2E\x2E\x2E"); // NET_MESSAGE_CANCEL
static_assert(rusGameText[79] == "\xD1\xE8\xED\xF5\xF0\xEE\xED\xE8\xE7\xE0\xF6\xE8\xFF\x2E\x2E\x2E"); // NET_MESSAGE_SYNC
static_assert(rusGameText[80] == "\xCE\xE1\xEC\xE5\xED\x20\xE4\xE0\xED\xED\xFB\xEC\xE8\x2E\x2E\x2E"); // NET_MESSAGE_SERVERCONNECT
static_assert(rusGameText[81] == "\xCE\xF2\xEF\xF0\xE0\xE2\xEA\xE0\x20\xEF\xEE\xE2\xF2\xEE\xF0\xE0\x2E\x2E\x2E"); // NET_MESSAGE_REPLAYUPLOADING
static_assert(rusGameText[82] == "\xC7\xE0\xE3\xF0\xF3\xE7\xEA\xE0\x20\xEF\xEE\xE2\xF2\xEE\xF0\xE0\x2E\x2E\x2E"); // NET_MESSAGE_REPLAYDOWNLOADING
static_assert(rusGameText[83] == "\xD1\xEE\xEF\xE5\xF0\xED\xE8\xEA\x20\xED\xE0\xE9\xE4\xE5\xED\x2E"); // NET_MESSAGE_MATCHING_SUCCESS
static_assert(rusGameText[84] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xE8\xED\xE8\xF6\xE8\xE0\xEB\xE8\xE7\xE8\xF0\xEE\xE2\xE0\xF2\xFC\x20\xF1\xE5\xF2\xFC\x2E"); // NET_MESSAGE_ERROR_INIT
static_assert(rusGameText[85] == "\xD1\xEE\xE5\xE4\xE8\xED\xE5\xED\xE8\xE5\x20\xF1\x20\xF1\xE5\xF0\xE2\xE5\xF0\xEE\xEC\x20\x53\x74\x65\x61\x6D\x20\xEF\xEE\xF2\xE5\xF0\xFF\xED\xEE\x2E\x5C\x6E\xC2\xEE\xE7\xE2\xF0\xE0\xF2\x20\xE2\x20\xE3\xEB\xE0\xE2\xED\xEE\xE5\x20\xEC\xE5\xED\xFE\x2E"); // NET_MESSAGE_ERROR_DISCONNECT
static_assert(rusGameText[86] == "\xCD\xE0\x20\xE2\xE0\xF8\xE5\xE9\x20\xF3\xF7\xB8\xF2\xED\xEE\xE9\x20\xE7\xE0\xEF\xE8\xF1\xE8\x20\xE2\xEA\xEB\xFE\xF7\xB8\xED\x20\xF0\xEE\xE4\xE8\xF2\xE5\xEB\xFC\xF1\xEA\xE8\xE9\x20\xEA\xEE\xED\xF2\xF0\xEE\xEB\xFC\x2C\x5C\x6E\xF1\xE5\xF2\xE5\xE2\xFB\xE5\x20\xF1\xEB\xF3\xE6\xE1\xFB\x20\xED\xE5\xE4\xEE\xF1\xF2\xF3\xEF\xED\xFB\x2E"); // NET_MESSAGE_ERROR_RATING_AGE
static_assert(rusGameText[87] == "\xCE\xF8\xE8\xE1\xEA\xE0\x20\xEF\xF0\xE8\x20\xF1\xEE\xE7\xE4\xE0\xED\xE8\xE8\x20\xEA\xEE\xEC\xED\xE0\xF2\xFB\x2E"); // NET_MESSAGE_ERROR_CREATE
static_assert(rusGameText[88] == "\xCD\xE5\xE4\xEE\xEF\xF3\xF1\xF2\xE8\xEC\xEE\xE5\x20\xE8\xEC\xFF\x20\xEA\xEE\xEC\xED\xE0\xF2\xFB\x2E"); // NET_MESSAGE_ERROR_SESSIONNAME
static_assert(rusGameText[89] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xEF\xEE\xE4\xEE\xE1\xF0\xE0\xF2\xFC\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xE0\x2E"); // NET_MESSAGE_ERROR_MATCHING
static_assert(rusGameText[90] == "\xCE\xF8\xE8\xE1\xEA\xE0\x20\xEF\xF0\xE8\x20\xEF\xEE\xE8\xF1\xEA\xE5\x20\xEA\xEE\xEC\xED\xE0\xF2\xFB\x2E"); // NET_MESSAGE_ERROR_SEARCH
static_assert(rusGameText[91] == "\xC2\xF5\xEE\xE4\x20\xED\xE5\xE2\xEE\xE7\xEC\xEE\xE6\xE5\xED\x20\xE8\xE7\x2D\xE7\xE0\x20\xEE\xE3\xF0\xE0\xED\xE8\xF7\xE5\xED\xE8\xFF\x20\xEF\xEE\x20\xF1\xEA\xEE\xF0\xEE\xF1\xF2\xE8\x20\xF1\xE2\xFF\xE7\xE8\x2E"); // NET_MESSAGE_ERROR_RTTFILTER
static_assert(rusGameText[92] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xEF\xEE\xE4\xEA\xEB\xFE\xF7\xE8\xF2\xFC\xF1\xFF\x20\xEA\x20\xEA\xEE\xEC\xED\xE0\xF2\xE5\x2E"); // NET_MESSAGE_ERROR_CONNECT
static_assert(rusGameText[93] == "\xCA\xEE\xEC\xED\xE0\xF2\xE0\x20\xE7\xE0\xEF\xEE\xEB\xED\xE5\xED\xE0\x2E"); // NET_MESSAGE_ERROR_OVER
static_assert(rusGameText[94] == "\xC2\xE5\xF0\xF1\xE8\xE8\x20\xE8\xE3\xF0\xFB\x20\xED\xE5\x20\xF1\xEE\xE2\xEF\xE0\xE4\xE0\xFE\xF2\x2E\x20\xCF\xEE\xE4\xEA\xEB\xFE\xF7\xE5\xED\xE8\xE5\x20\xED\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x2E"); // NET_MESSAGE_ERROR_VERSION
static_assert(rusGameText[95] == "\xC2\xE5\xF0\xF1\xE8\xFF\x20\xED\xE5\x20\xF1\xEE\xE2\xEF\xE0\xE4\xE0\xE5\xF2\x2C\x20\xFD\xF2\xEE\xF2\x20\xEF\xEE\xE2\xF2\xEE\xF0\x20\xED\xE5\xE2\xEE\xE7\xEC\xEE\xE6\xED\xEE\x20\xE2\xEE\xF1\xEF\xF0\xEE\xE8\xE7\xE2\xE5\xF1\xF2\xE8\x2E"); // NET_MESSAGE_ERROR_REPLAYVERSION
static_assert(rusGameText[96] == "\xD1\xEE\xE5\xE4\xE8\xED\xE5\xED\xE8\xE5\x20\xEF\xF0\xE5\xF0\xE2\xE0\xED\xEE\x20\xE8\xEB\xE8\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\x20\xED\xE5\x20\xEE\xF2\xE2\xE5\xF7\xE0\xE5\xF2\x2E"); // NET_MESSAGE_ERROR_RANKMATCH_LOSTBATTELER
static_assert(rusGameText[97] == "\xD1\xEE\xE5\xE4\xE8\xED\xE5\xED\xE8\xE5\x20\xF1\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xEE\xEC\x20\xEF\xF0\xE5\xF0\xE2\xE0\xED\xEE\x2E"); // NET_MESSAGE_ERROR_RANKMATCH_LEAVEBATTELER
static_assert(rusGameText[98] == "\xD1\xEE\xE5\xE4\xE8\xED\xE5\xED\xE8\xE5\x20\xEF\xF0\xE5\xF0\xE2\xE0\xED\xEE\x20\xE8\xEB\xE8\x20\xE2\xEB\xE0\xE4\xE5\xEB\xE5\xF6\x20\xEA\xEE\xEC\xED\xE0\xF2\xFB\x20\xED\xE5\x20\xEE\xF2\xE2\xE5\xF7\xE0\xE5\xF2\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_HOSTLOST
static_assert(rusGameText[99] == "\xC2\xEB\xE0\xE4\xE5\xEB\xE5\xF6\x20\xEA\xEE\xEC\xED\xE0\xF2\xFB\x20\xE8\xF1\xEA\xEB\xFE\xF7\xE8\xEB\x20\xE2\xE0\xF1\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_KICKED
static_assert(rusGameText[100] == "\xCA\xEE\xEC\xED\xE0\xF2\xE0\x20\xF0\xE0\xF1\xEF\xF3\xF9\xE5\xED\xE0\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_BREAKUP
static_assert(rusGameText[101] == "\xD1\xEE\xE5\xE4\xE8\xED\xE5\xED\xE8\xE5\x20\xF1\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xEE\xEC\x20\xEF\xF0\xE5\xF0\xE2\xE0\xED\xEE\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_LEAVEBATTELER
static_assert(rusGameText[102] == "\xD1\xEE\xE5\xE4\xE8\xED\xE5\xED\xE8\xE5\x20\xF1\x20\xF5\xEE\xF1\xF2\xEE\xEC\x20\xEF\xF0\xE5\xF0\xE2\xE0\xED\xEE\x20\xE8\xE7\x2D\xE7\xE0\x20\xE7\xE0\xE4\xE5\xF0\xE6\xEA\xE8\x20\xF1\xE2\xFF\xE7\xE8\x2E\x5C\x6E\xCD\xE0\xE1\xEB\xFE\xE4\xE5\xED\xE8\xE5\x20\xED\xE5\xE2\xEE\xE7\xEC\xEE\xE6\xED\xEE\x2E\x20\xC2\xEE\xE7\xE2\xF0\xE0\xF2\x20\xE2\x20\xF1\xE5\xF2\xE5\xE2\xEE\xE5\x20\xEC\xE5\xED\xFE\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_SPECTATE_OVER
static_assert(rusGameText[103] == "\xC8\xE7\xEC\xE5\xED\xE8\xEB\xF1\xFF\x20\xF1\xF2\xE0\xF2\xF3\xF1\x20\xE2\xF5\xEE\xE4\xE0\x20\xE8\xE3\xF0\xEE\xEA\xE0\x2E\x5C\x6E\xC2\xEE\xE7\xE2\xF0\xE0\xF2\x20\xED\xE0\x20\xF2\xE8\xF2\xF3\xEB\xFC\xED\xFB\xE9\x20\xFD\xEA\xF0\xE0\xED\x2E"); // NET_MESSAGE_ERROR_SIGNCHANGE
static_assert(rusGameText[104] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xE7\xE0\xE3\xF0\xF3\xE7\xE8\xF2\xFC\x20\xF0\xE5\xE9\xF2\xE8\xED\xE3\x2E"); // NET_MESSAGE_ERROR_WEEKRANK
static_assert(rusGameText[105] == "\xD4\xF3\xED\xEA\xF6\xE8\xFF\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\xED\xE5\x20\xE2\xEA\xEB\xFE\xF7\xE5\xED\xE0\x2E"); // NET_MESSAGE_CLOUD_ERROR_00
static_assert(rusGameText[106] == "\xD3\x20\xEF\xEE\xEB\xFC\xE7\xEE\xE2\xE0\xF2\xE5\xEB\xFF\x20\xED\xE5\x20\xE2\xEA\xEB\xFE\xF7\xE5\xED\xE0\x20\xF4\xF3\xED\xEA\xF6\xE8\xFF\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x2E"); // NET_MESSAGE_CLOUD_ERROR_01
static_assert(rusGameText[107] == "\xC5\xF1\xEB\xE8\x20\xE2\xFB\x20\xE8\xE7\xEC\xE5\xED\xE8\xEB\xE8\x20\xED\xE0\xF1\xF2\xF0\xEE\xE9\xEA\xE8\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\xE2\xEE\x20\xE2\xF0\xE5\xEC\xFF\x20\xF0\xE0\xE1\xEE\xF2\xFB\x2C\x5C\x6E\xEF\xEE\xE6\xE0\xEB\xF3\xE9\xF1\xF2\xE0\x2C\x20\xEF\xE5\xF0\xE5\xE7\xE0\xE9\xE4\xE8\xF2\xE5\x20\xE2\x20\xF1\xE5\xF2\xE5\xE2\xEE\xE9\x20\xF0\xE5\xE6\xE8\xEC\x2E"); // NET_MESSAGE_CLOUD
static_assert(rusGameText[108] == "\xCF\xEE\xE6\xE0\xEB\xF3\xE9\xF1\xF2\xE0\x2C\x20\xE2\xEA\xEB\xFE\xF7\xE8\xF2\xE5\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\xE2\x20\xED\xE0\xF1\xF2\xF0\xEE\xE9\xEA\xE0\xF5\x2E"); // NET_MESSAGE_RANK_CLOUD
static_assert(rusGameText[109] == "\xD0\xE5\xEA\xEE\xEC\xE5\xED\xE4\xF3\xE5\xF2\xF1\xFF\x20\xE2\xEA\xEB\xFE\xF7\xE8\xF2\xFC\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\xE2\x20\xED\xE0\xF1\xF2\xF0\xEE\xE9\xEA\xE0\xF5\x2E"); // NET_MESSAGE_PLAYER_CLOUD
static_assert(rusGameText[110] == "\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\xED\xE5\x20\xE2\xEA\xEB\xFE\xF7\xB8\xED\x20\xE2\x20\xED\xE0\xF1\xF2\xF0\xEE\xE9\xEA\xE0\xF5\x2C\x20\xF0\xE5\xE7\xF3\xEB\xFC\xF2\xE0\xF2\xFB\x20\xE1\xEE\xFF\x20\xED\xE5\x20\xF1\xEE\xF5\xF0\xE0\xED\xE5\xED\xFB\x2E"); // NET_MESSAGE_RESULT_CLOUD
static_assert(rusGameText[111] == "\xC4\xE0\xED\xED\xFB\xE5\x20\xE8\xE3\xF0\xEE\xEA\xE0\x20\xED\xE5\x20\xED\xE0\xE9\xE4\xE5\xED\xFB\x2E\x20\xD1\xEE\xE7\xE4\xE0\xF2\xFC\x20\xED\xEE\xE2\xFB\xE9\x20\xEF\xF0\xEE\xF4\xE8\xEB\xFC\x3F"); // NET_MESSAGE_ASK_INFO_CREATE
static_assert(rusGameText[112] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xE7\xE0\xE3\xF0\xF3\xE7\xE8\xF2\xFC\x20\xE4\xE0\xED\xED\xFB\xE5\x20\xE8\xE3\xF0\xEE\xEA\xE0\x2E\x20\xCF\xEE\xE2\xF2\xEE\xF0\xE8\xF2\xFC\x20\xEF\xEE\xEF\xFB\xF2\xEA\xF3\x3F"); // NET_MESSAGE_ASK_INFO_RETRY
static_assert(rusGameText[113] == "\xCF\xF0\xE8\x20\xF1\xEE\xE7\xE4\xE0\xED\xE8\xE8\x20\xED\xEE\xE2\xEE\xE3\xEE\x20\xEF\xF0\xEE\xF4\xE8\xEB\xFF\x20\xE4\xE0\xED\xED\xFB\xE5\x20\xE8\xE3\xF0\xEE\xEA\xE0\x20\xE1\xF3\xE4\xF3\xF2\x20\xF1\xE1\xF0\xEE\xF8\xE5\xED\xFB\x2E\x20\xCF\xF0\xEE\xE4\xEE\xEB\xE6\xE8\xF2\xFC\x3F"); // NET_MESSAGE_ASK_INFO_RECREATE
static_assert(rusGameText[114] == "\xCD\xE0\x20\xF1\xE5\xF0\xE2\xE5\xF0\xE5\x20\xED\xE0\xE9\xE4\xE5\xED\xFB\x20\xE2\xE0\xF8\xE8\x20\xE4\xE0\xED\xED\xFB\xE5\x20\xE8\xE3\xF0\xEE\xEA\xE0\x2E\x20\xC2\xEE\xF1\xF1\xF2\xE0\xED\xEE\xE2\xE8\xF2\xFC\x20\xE8\xF5\x3F"); // NET_MESSAGE_ASK_INFO_RESTORE
static_assert(rusGameText[115] == "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xE2\x20\xE3\xEB\xE0\xE2\xED\xEE\xE5\x20\xEC\xE5\xED\xFE\x3F"); // NET_MESSAGE_ASK_INFO_RETURN
static_assert(rusGameText[116] == "\xD1\xEE\xF5\xF0\xE0\xED\xE8\xF2\xFC\x20\xFD\xF2\xEE\xF2\x20\xEF\xEE\xE2\xF2\xEE\xF0\x3F"); // NET_MESSAGE_ASK_REPLAYSAVE
static_assert(rusGameText[117] == "\xC7\xE0\xE3\xF0\xF3\xE7\xE8\xF2\xFC\x20\xEF\xEE\xE2\xF2\xEE\xF0\x20\xFD\xF2\xEE\xE3\xEE\x20\xE8\xE3\xF0\xEE\xEA\xE0\x3F"); // NET_MESSAGE_ASK_REPLAYDOWNLOAD
static_assert(rusGameText[118] == "\xC2\xFB\xE9\xF2\xE8\x20\xE8\xE7\x20\xEA\xEE\xEC\xED\xE0\xF2\xFB\x3F"); // NET_MESSAGE_ASK_OUTROOM
static_assert(rusGameText[119] == "\xD0\xE0\xF1\xEF\xF3\xF1\xF2\xE8\xF2\xFC\x20\xEA\xEE\xEC\xED\xE0\xF2\xF3\x3F"); // NET_MESSAGE_ASK_OUTROOMFORHOST
static_assert(rusGameText[120] == "\xC8\xF1\xEA\xEB\xFE\xF7\xE8\xF2\xFC\x20\xFD\xF2\xEE\xE3\xEE\x20\xF3\xF7\xE0\xF1\xF2\xED\xE8\xEA\xE0\x20\xE8\xE7\x20\xEA\xEE\xEC\xED\xE0\xF2\xFB\x3F"); // NET_MESSAGE_ASK_KICK
static_assert(rusGameText[121] == "\xCD\xE0\xF7\xE0\xF2\xFC\x20\xEE\xE6\xE8\xE4\xE0\xED\xE8\xE5\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xE0\x20\xE2\x20\xF2\xF0\xE5\xED\xE8\xF0\xEE\xE2\xEA\xE5\x3F"); // NET_MESSAGE_ASK_TRAININGWAIT
static_assert(rusGameText[122] == "\xC8\xE3\xF0\xEE\xEA\x20\xE2\xEE\xF8\xB8\xEB\x20\xE2\x20\xEA\xEE\xEC\xED\xE0\xF2\xF3\x2E\x20\xCF\xEE\xE6\xE0\xEB\xF3\xE9\xF1\xF2\xE0\x2C\x20\xE2\xE5\xF0\xED\xE8\xF2\xE5\xF1\xFC\x20\xE2\x20\xEA\xEE\xEC\xED\xE0\xF2\xF3\x2E"); // NET_MESSAGE_PLAYERCOMING
static_assert(rusGameText[123] == "\xCA\xEE\xEC\xED\xE0\xF2\xFB\x20\xED\xE5\x20\xED\xE0\xE9\xE4\xE5\xED\xFB\x2E"); // NET_MESSAGE_ROOMZERO
static_assert(rusGameText[124] == "\xD2\xE5\xEA\xF3\xF9\xE0\xFF\x20\xE8\xE3\xF0\xE0\x20\xE1\xF3\xE4\xE5\xF2\x20\xEF\xF0\xE5\xF0\xE2\xE0\xED\xE0\x20\xE4\xEB\xFF\x20\xEF\xE5\xF0\xE5\xF5\xEE\xE4\xE0\x20\xEF\xEE\x20\xEF\xF0\xE8\xE3\xEB\xE0\xF8\xE5\xED\xE8\xFE\x2E\x5C\x6E\xCD\xE5\xF1\xEE\xF5\xF0\xE0\xED\xB8\xED\xED\xFB\xE9\x20\xEF\xF0\xEE\xE3\xF0\xE5\xF1\xF1\x20\xE1\xF3\xE4\xE5\xF2\x20\xF3\xF2\xE5\xF0\xFF\xED\x2E"); // NET_MESSAGE_INVITE
static_assert(rusGameText[125] == "\xCD\xE5\xE2\xEE\xE7\xEC\xEE\xE6\xED\xEE\x20\xEF\xF0\xE8\xED\xFF\xF2\xFC\x20\xEF\xF0\xE8\xE3\xEB\xE0\xF8\xE5\xED\xE8\xE5\x20\xE2\xEE\x20\xE2\xF0\xE5\xEC\xFF\x20\xF2\xE5\xEA\xF3\xF9\xE5\xE9\x20\xEE\xEF\xE5\xF0\xE0\xF6\xE8\xE8\x2E"); // NET_MESSAGE_INVITE_ERROR
static_assert(rusGameText[126] == "\xCD\xE5\xE2\xEE\xE7\xEC\xEE\xE6\xED\xEE\x20\xEF\xF0\xE8\xED\xFF\xF2\xFC\x20\xEF\xF0\xE8\xE3\xEB\xE0\xF8\xE5\xED\xE8\xE5\x2C\x20\xEF\xEE\xEA\xE0\x20\xE2\xFB\x20\xED\xE0\xF5\xEE\xE4\xE8\xF2\xE5\xF1\xFC\x20\xE2\x20\xF1\xE5\xE0\xED\xF1\xE5\x2E"); // NET_MESSAGE_INVITE_SESSIONDOING
static_assert(rusGameText[127] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xEE\xE1\xED\xEE\xE2\xE8\xF2\xFC\x20\xE4\xE0\xED\xED\xFB\xE5\x20\xE8\xE3\xF0\xEE\xEA\xE0\x2E"); // NET_MESSAGE_ERROR_INFOUPDATE
static_assert(rusGameText[128] == "\xCF\xEE\xE2\xF2\xEE\xF0\xE8\xF2\xFC\x20\xEF\xEE\xEF\xFB\xF2\xEA\xF3\x3F"); // NET_MESSAGE_SCOREUP_ASK_RETRY
static_assert(rusGameText[129] == "\xCE\xF2\xEF\xF0\xE0\xE2\xE8\xF2\xFC\x20\xED\xE0\xE1\xF0\xE0\xED\xED\xFB\xE5\x20\xEE\xF7\xEA\xE8\x20\xED\xE0\x20\xF1\xE5\xF0\xE2\xE5\xF0\x3F\x5C\x6E\x28\xC2\x20\xF0\xE5\xE9\xF2\xE8\xED\xE3\xE5\x20\xF0\xE5\xE3\xE8\xF1\xF2\xF0\xE8\xF0\xF3\xE5\xF2\xF1\xFF\x20\xF2\xEE\xEB\xFC\xEA\xEE\x20\xED\xEE\xE2\xFB\xE9\x20\xEB\xE8\xF7\xED\xFB\xE9\x20\xF0\xE5\xEA\xEE\xF0\xE4\x29"); // NET_MESSAGE_SCOREUP_UPLOAD
static_assert(rusGameText[130] == "\xCE\xF2\xEF\xF0\xE0\xE2\xEA\xE0\x20\xEE\xF7\xEA\xEE\xE2\x2E\x2E\x2E"); // NET_MESSAGE_SCOREUP_SERVER_ACCESS
static_assert(rusGameText[131] == "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xEE\xF2\xEF\xF0\xE0\xE2\xE8\xF2\xFC\x20\xEE\xF7\xEA\xE8\x2E"); // NET_MESSAGE_SCOREUP_ERROR_UPLOAD
static_assert(rusGameText[132] == "\xC7\xE0\xE3\xF0\xF3\xE7\xEA\xE0\x2E\x2E\x2E"); // NET_MESSAGE_RANKING_GET
static_assert(rusGameText[133] == "\xCF\xF0\xEE\xE2\xE5\xF0\xEA\xE0\x20\xF1\xE2\xFF\xE7\xE8\x20\xF1\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xEE\xEC\x2E\x20\xCF\xEE\xE6\xE0\xEB\xF3\xE9\xF1\xF2\xE0\x2C\x20\xEF\xEE\xE4\xEE\xE6\xE4\xE8\xF2\xE5"); // NET_MESSAGE_CONNECT_CHECK
static_assert(fraGameText[0] == "\x43\x6F\x75\x70\x73\x20\x64\x75\x20\x63\x6F\x6D\x62\x6F"); // TRAINING_COMBO
static_assert(fraGameText[1] == "\x44\xE9\x67\xE2\x74\x73"); // TRAINING_DAMAGE
static_assert(fraGameText[2] == "\x44\xE9\x67\xE2\x74\x73\x20\x56\x53"); // TRAINING_VS_DAMAGE
static_assert(fraGameText[3] == "\x43\x6F\x72\x72\x65\x63\x74\x69\x6F\x6E\x20\x64\x65\x73\x20\x64\xE9\x67\xE2\x74\x73"); // TRAINING_HOSEI
static_assert(fraGameText[4] == "\x4D\x61\x6C\x75\x73\x20\x52\x65\x76\x65\x72\x73\x65\x20\x42\x65\x61\x74"); // TRAINING_PENALTY
static_assert(fraGameText[5] == "\x49\x6E\x76\x75\x6C\x6E\x2E\x20\x61\x75\x78\x20\x63\x6F\x75\x70\x73"); // TRAINING_DAGEKI_MUTEKI
static_assert(fraGameText[6] == "\x49\x6E\x76\x75\x6C\x6E\x2E\x20\x61\x75\x78\x20\x70\x72\x69\x73\x65\x73"); // TRAINING_NAGE_MUTEKI
static_assert(fraGameText[7] == "\x53\x61\x6E\x73\x20\x7A\x6F\x6E\x65\x20\x76\x75\x6C\x6E\xE9\x72\x61\x62\x6C\x65"); // TRAINING_YARARE
static_assert(fraGameText[8] == "\x53\x75\x70\x65\x72\x20\x61\x72\x6D\x75\x72\x65"); // TRAINING_ARMOR
static_assert(fraGameText[9] == "\x53\x75\x70\x65\x72\x20\x61\x72\x6D\x75\x72\x65\x20\x61\x63\x74\x69\x76\x65"); // TRAINING_ARMOR_ON
static_assert(fraGameText[10] == "\x45\x66\x66\x61\x63\x65\x72\x20\x6C\x27\x65\x6E\x72\x65\x67\x69\x73\x74\x72\x65\x6D\x65\x6E\x74\x20\x64\x75\x20\x6D\x61\x6E\x6E\x65\x71\x75\x69\x6E\x20\x64\x61\x6E\x73\x20\x6C\x61\x20\x63\x61\x73\x65\x20\x25\x64\x20\x3F"); // TRAINING_REPLAY_INIT
static_assert(fraGameText[11] == "\x4C\x61\x20\x63\x61\x73\x65\x20\x25\x64\x20\x63\x6F\x6E\x74\x69\x65\x6E\x74\x20\x75\x6E\x20\x65\x6E\x72\x65\x67\x69\x73\x74\x72\x65\x6D\x65\x6E\x74\x2E\x20\x4C\x27\xE9\x63\x72\x61\x73\x65\x72\x20\x3F"); // TRAINING_REPLAY_WRITE
static_assert(fraGameText[12] == "\x52\x65\x76\x65\x6E\x69\x72\x20\x61\x75\x20\x63\x68\x6F\x69\x78\x20\x64\x75\x20\x70\x65\x72\x73\x6F\x6E\x6E\x61\x67\x65\x20\x3F"); // TRAINING_RETURN_CHARA
static_assert(fraGameText[13] == "\x52\x65\x76\x65\x6E\x69\x72\x20\x61\x75\x20\x6D\x65\x6E\x75\x20\x70\x72\x69\x6E\x63\x69\x70\x61\x6C\x20\x3F"); // TRAINING_RETURN_MAIN
static_assert(fraGameText[14] == "\x52\x65\x76\x65\x6E\x69\x72\x20\x61\x75\x20\x6D\x65\x6E\x75\x20\x64\x65\x73\x20\x63\x6F\x6D\x62\x61\x74\x73\x20\x65\x6E\x20\x6C\x69\x67\x6E\x65\x20\x3F"); // BATTLE_RETURN_NET
static_assert(fraGameText[15] == "\x52\x65\x76\x65\x6E\x69\x72\x20\x61\x75\x20\x6D\x65\x6E\x75\x20\x70\x72\x69\x6E\x63\x69\x70\x61\x6C\x20\x3F"); // BATTLE_RETURN_MAIN
static_assert(fraGameText[16] == "\x52\x65\x76\x65\x6E\x69\x72\x20\x61\x75\x20\x63\x68\x6F\x69\x78\x20\x64\x75\x20\x70\x65\x72\x73\x6F\x6E\x6E\x61\x67\x65\x20\x3F"); // BATTLE_RETURN_CHARA
static_assert(fraGameText[17] == "\x52\x65\x76\x65\x6E\x69\x72\x20\xE0\x20\x6C\x61\x20\x6C\x69\x73\x74\x65\x20\x64\x65\x73\x20\x72\x65\x70\x6C\x61\x79\x73\x20\x3F"); // BATTLE_RETURN_REPLAY
static_assert(fraGameText[18] == "\x52\x65\x76\x65\x6E\x69\x72\x20\x61\x75\x20\x6D\x65\x6E\x75\x20\x65\x6E\x20\x6C\x69\x67\x6E\x65\x20\x3F"); // BATTLE_RETURN_RANK
static_assert(fraGameText[19] == "\x52\x65\x76\x65\x6E\x69\x72\x20\x61\x75\x20\x73\x61\x6C\x6F\x6E\x20\x3F"); // BATTLE_RETURN_PLAYER
static_assert(fraGameText[20] == "\x46\x61\x6D\x69\x6C\x6C\x65\x20\x64\x27\x61\x64\x72\x65\x73\x73\x65\x73\x20\x6E\x6F\x6E\x20\x70\x72\x69\x73\x65\x20\x65\x6E\x20\x63\x68\x61\x72\x67\x65\x2E"); // NETWORK_ERROR1
static_assert(fraGameText[21] == "\x41\x70\x70\x6C\x69\x63\x61\x74\x69\x6F\x6E\x20\x64\x69\x73\x74\x61\x6E\x74\x65\x20\x69\x6E\x74\x72\x6F\x75\x76\x61\x62\x6C\x65\x2E"); // NETWORK_ERROR2
static_assert(fraGameText[22] == "\x45\x6E\x76\x6F\x69\x20\x64\x65\x73\x20\x64\x6F\x6E\x6E\xE9\x65\x73\x20\x61\x75\x20\x73\x65\x72\x76\x65\x75\x72\x20\x69\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x2E"); // NETWORK_ERROR3
static_assert(fraGameText[23] == "\x5A\x6F\x6E\x65\x20\x74\x61\x6D\x70\x6F\x6E\x20\x6E\x6F\x6E\x20\x76\x61\x6C\x69\x64\x65\x2E"); // NETWORK_ERROR4
static_assert(fraGameText[24] == "\x50\x61\x72\x61\x6D\xE8\x74\x72\x65\x73\x20\x6E\x6F\x6E\x20\x72\x65\x63\x6F\x6E\x6E\x75\x73\x2E"); // NETWORK_ERROR5
static_assert(fraGameText[25] == "\x43\x65\x20\x70\x6F\x69\x6E\x74\x20\x64\x65\x20\x63\x6F\x6D\x6D\x75\x6E\x69\x63\x61\x74\x69\x6F\x6E\x20\x65\x73\x74\x20\x64\xE9\x6A\xE0\x20\x75\x74\x69\x6C\x69\x73\xE9\x2E"); // NETWORK_ERROR6
static_assert(fraGameText[26] == "\x54\x72\x6F\x70\x20\x64\x65\x20\x70\x6F\x69\x6E\x74\x73\x20\x64\x65\x20\x63\x6F\x6D\x6D\x75\x6E\x69\x63\x61\x74\x69\x6F\x6E\x20\x6F\x75\x76\x65\x72\x74\x73\x2E"); // NETWORK_ERROR7
static_assert(fraGameText[27] == "\x4D\xE9\x6D\x6F\x69\x72\x65\x20\x69\x6E\x73\x75\x66\x66\x69\x73\x61\x6E\x74\x65\x2E"); // NETWORK_ERROR8
static_assert(fraGameText[28] == "\x4C\x65\x20\x70\x6F\x69\x6E\x74\x20\x64\x65\x20\x63\x6F\x6D\x6D\x75\x6E\x69\x63\x61\x74\x69\x6F\x6E\x20\x75\x74\x69\x6C\x69\x73\xE9\x20\x6E\x27\xE9\x74\x61\x69\x74\x20\x70\x61\x73\x20\x63\x6F\x6E\x6E\x65\x63\x74\xE9\x2E"); // NETWORK_ERROR9
static_assert(fraGameText[29] == "\x44\xE9\x6C\x61\x69\x20\x64\x27\x61\x74\x74\x65\x6E\x74\x65\x20\x64\xE9\x70\x61\x73\x73\xE9\x2E"); // NETWORK_ERROR10
static_assert(fraGameText[30] == "\x55\x6E\x65\x20\x70\x61\x72\x74\x69\x65\x20\x64\x65\x20\x6C\x27\x61\x64\x72\x65\x73\x73\x65\x20\x65\x73\x74\x20\x69\x6E\x63\x6F\x72\x72\x65\x63\x74\x65\x2E"); // NETWORK_ERROR11
static_assert(fraGameText[31] == "\x43\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x69\x6E\x74\x65\x72\x72\x6F\x6D\x70\x75\x65\x2E"); // NETWORK_ERROR12
static_assert(fraGameText[32] == "\x45\x72\x72\x65\x75\x72\x20\x69\x6E\x63\x6F\x6E\x6E\x75\x65\x2E"); // NETWORK_ERROR13
static_assert(fraGameText[33] == "\x46\x69\x63\x68\x69\x65\x72\x20\x74\x65\x78\x74\x65\x20\x6E\x6F\x6E\x20\x63\x68\x61\x72\x67\xE9\x2E"); // SCRIPT_ERROR
static_assert(fraGameText[34] == "\x49\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x20\x64\x65\x20\x63\x72\xE9\x65\x72\x20\x6C\x65\x20\x66\x69\x6C\x20\x64\x27\x65\x78\xE9\x63\x75\x74\x69\x6F\x6E\x2E"); // CHARADATA_ERROR
static_assert(fraGameText[35] == "\x41\x73\x73\x69\x67\x6E\x65\x7A\x20\x75\x6E\x65\x20\x74\x6F\x75\x63\x68\x65\x20\xE0\x20\x6C\x61\x20\x64\x69\x72\x65\x63\x74\x69\x6F\x6E\x20\xAB\x20\x48\x61\x75\x74\x20\xBB\x2E"); // KEYCONFIG_UP
static_assert(fraGameText[36] == "\x41\x73\x73\x69\x67\x6E\x65\x7A\x20\x75\x6E\x65\x20\x74\x6F\x75\x63\x68\x65\x20\xE0\x20\x6C\x61\x20\x64\x69\x72\x65\x63\x74\x69\x6F\x6E\x20\xAB\x20\x42\x61\x73\x20\xBB\x2E"); // KEYCONFIG_DOWN
static_assert(fraGameText[37] == "\x41\x73\x73\x69\x67\x6E\x65\x7A\x20\x75\x6E\x65\x20\x74\x6F\x75\x63\x68\x65\x20\xE0\x20\x6C\x61\x20\x64\x69\x72\x65\x63\x74\x69\x6F\x6E\x20\xAB\x20\x47\x61\x75\x63\x68\x65\x20\xBB\x2E"); // KEYCONFIG_LEFT
static_assert(fraGameText[38] == "\x41\x73\x73\x69\x67\x6E\x65\x7A\x20\x75\x6E\x65\x20\x74\x6F\x75\x63\x68\x65\x20\xE0\x20\x6C\x61\x20\x64\x69\x72\x65\x63\x74\x69\x6F\x6E\x20\xAB\x20\x44\x72\x6F\x69\x74\x65\x20\xBB\x2E"); // KEYCONFIG_RIGHT
static_assert(fraGameText[39] == "\x4F\x75\x76\x72\x65\x20\x6C\x65\x20\x6D\x65\x6E\x75\x20\x6F\x75\x20\x6D\x65\x74\x20\x6C\x65\x20\x6A\x65\x75\x20\x65\x6E\x20\x70\x61\x75\x73\x65\x2E"); // KEYCONFIG_PAUSE
static_assert(fraGameText[40] == "\x56\x61\x6C\x69\x64\x65\x20\x75\x6E\x20\x63\x68\x6F\x69\x78\x20\x64\x61\x6E\x73\x20\x6C\x65\x73\x20\x6D\x65\x6E\x75\x73\x2E\x5C\x6E\x55\x74\x69\x6C\x69\x73\x65\x7A\x20\x64\x65\x20\x70\x72\xE9\x66\xE9\x72\x65\x6E\x63\x65\x20\x6C\x61\x20\x6D\xEA\x6D\x65\x20\x74\x6F\x75\x63\x68\x65\x20\x71\x75\x65\x20\x70\x6F\x75\x72\x20\x41\x2E"); // KEYCONFIG_ENTER
static_assert(fraGameText[41] == "\x41\x6E\x6E\x75\x6C\x65\x20\x75\x6E\x20\x63\x68\x6F\x69\x78\x20\x64\x61\x6E\x73\x20\x6C\x65\x73\x20\x6D\x65\x6E\x75\x73\x2E\x5C\x6E\x55\x74\x69\x6C\x69\x73\x65\x7A\x20\x64\x65\x20\x70\x72\xE9\x66\xE9\x72\x65\x6E\x63\x65\x20\x6C\x61\x20\x6D\xEA\x6D\x65\x20\x74\x6F\x75\x63\x68\x65\x20\x71\x75\x65\x20\x70\x6F\x75\x72\x20\x42\x2E"); // KEYCONFIG_CANCEL
static_assert(fraGameText[42] == "\x44\xE9\x63\x6C\x65\x6E\x63\x68\x65\x20\x75\x6E\x65\x20\x61\x74\x74\x61\x71\x75\x65\x20\x66\x61\x69\x62\x6C\x65\x2E"); // KEYCONFIG_A
static_assert(fraGameText[43] == "\x44\xE9\x63\x6C\x65\x6E\x63\x68\x65\x20\x75\x6E\x65\x20\x61\x74\x74\x61\x71\x75\x65\x20\x6D\x6F\x79\x65\x6E\x6E\x65\x2E"); // KEYCONFIG_B
static_assert(fraGameText[44] == "\x44\xE9\x63\x6C\x65\x6E\x63\x68\x65\x20\x75\x6E\x65\x20\x61\x74\x74\x61\x71\x75\x65\x20\x66\x6F\x72\x74\x65\x2E"); // KEYCONFIG_C
static_assert(fraGameText[45] == "\x41\x63\x74\x69\x76\x65\x20\x6C\x65\x20\x53\x68\x69\x65\x6C\x64\x2E"); // KEYCONFIG_D
static_assert(fraGameText[46] == "\x44\xE9\x63\x6C\x65\x6E\x63\x68\x65\x20\x75\x6E\x65\x20\x61\x63\x74\x69\x6F\x6E\x20\x72\x61\x70\x69\x64\x65\x2E"); // KEYCONFIG_QA
static_assert(fraGameText[47] == "\x54\x6F\x75\x63\x68\x65\x20\x64\x65\x20\x66\x6F\x6E\x63\x74\x69\x6F\x6E\x20\x31\x2E\x5C\x6E\x43\x65\x74\x74\x65\x20\x74\x6F\x75\x63\x68\x65\x20\x65\x73\x74\x20\x66\x61\x63\x75\x6C\x74\x61\x74\x69\x76\x65\x2E\x5C\x6E\x4E\x65\x20\x6C\x75\x69\x20\x61\x74\x74\x72\x69\x62\x75\x65\x7A\x20\x61\x75\x63\x75\x6E\x65\x20\x61\x75\x74\x72\x65\x20\x63\x6F\x6D\x6D\x61\x6E\x64\x65\x2E"); // KEYCONFIG_FC1
static_assert(fraGameText[48] == "\x54\x6F\x75\x63\x68\x65\x20\x64\x65\x20\x66\x6F\x6E\x63\x74\x69\x6F\x6E\x20\x32\x2E\x5C\x6E\x43\x65\x74\x74\x65\x20\x74\x6F\x75\x63\x68\x65\x20\x65\x73\x74\x20\x66\x61\x63\x75\x6C\x74\x61\x74\x69\x76\x65\x2E\x5C\x6E\x4E\x65\x20\x6C\x75\x69\x20\x61\x74\x74\x72\x69\x62\x75\x65\x7A\x20\x61\x75\x63\x75\x6E\x65\x20\x61\x75\x74\x72\x65\x20\x63\x6F\x6D\x6D\x61\x6E\x64\x65\x2E"); // KEYCONFIG_FC2
static_assert(fraGameText[49] == "\x53\x69\x6D\x75\x6C\x65\x20\x75\x6E\x20\x61\x70\x70\x75\x69\x20\x73\x69\x6D\x75\x6C\x74\x61\x6E\xE9\x20\x73\x75\x72\x20\x41\x20\x65\x74\x20\x42\x2E\x5C\x6E\x43\x65\x74\x74\x65\x20\x74\x6F\x75\x63\x68\x65\x20\x65\x73\x74\x20\x66\x61\x63\x75\x6C\x74\x61\x74\x69\x76\x65\x2E\x5C\x6E\x4E\x65\x20\x6C\x75\x69\x20\x61\x74\x74\x72\x69\x62\x75\x65\x7A\x20\x61\x75\x63\x75\x6E\x65\x20\x61\x75\x74\x72\x65\x20\x63\x6F\x6D\x6D\x61\x6E\x64\x65\x2E"); // KEYCONFIG_EX
static_assert(fraGameText[50] == "\x45\x72\x72\x65\x75\x72\x20\x64\x27\x69\x64\x65\x6E\x74\x69\x66\x69\x61\x6E\x74\x20\x64\x65\x20\x6C\x69\x63\x65\x6E\x63\x65"); // LICENSE_ERROR
static_assert(fraGameText[51] == "\x4C\x65\x63\x74\x75\x72\x65\x20\x64\x65\x20\x6C\x27\x69\x64\x65\x6E\x74\x69\x66\x69\x61\x6E\x74\x20\x64\x65\x20\x6C\x69\x63\x65\x6E\x63\x65\x20\x69\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x2E\x20\x4C\x65\x20\x6A\x65\x75\x20\x76\x61\x20\x73\x65\x20\x66\x65\x72\x6D\x65\x72\x2E"); // LICENSE_ERROR_FINISH
static_assert(fraGameText[52] == "\x49\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x20\x64\x27\x69\x6E\x69\x74\x69\x61\x6C\x69\x73\x65\x72\x20\x44\x69\x72\x65\x63\x74\x33\x44\x2E"); // STARTUP_ERROR1
static_assert(fraGameText[53] == "\x49\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x20\x64\x65\x20\x63\x68\x61\x72\x67\x65\x72\x20\x6C\x65\x20\x66\x69\x63\x68\x69\x65\x72\x20\x64\x65\x20\x64\x6F\x6E\x6E\xE9\x65\x73\x2E\x5C\x6E\x56\x65\x75\x69\x6C\x6C\x65\x7A\x20\x72\xE9\x69\x6E\x73\x74\x61\x6C\x6C\x65\x72\x20\x6C\x65\x20\x6A\x65\x75\x2E"); // STARTUP_ERROR2
static_assert(fraGameText[54] == "\x49\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x20\x64\x65\x20\x63\x72\xE9\x65\x72\x20\x6C\x65\x20\x70\xE9\x72\x69\x70\x68\xE9\x72\x69\x71\x75\x65\x20\x44\x69\x72\x65\x63\x74\x33\x44\x2E"); // STARTUP_ERROR3
static_assert(fraGameText[55] == "\x43\x65\x20\x6A\x65\x75\x20\x6E\xE9\x63\x65\x73\x73\x69\x74\x65\x20\x75\x6E\x65\x20\x63\x61\x72\x74\x65\x20\x67\x72\x61\x70\x68\x69\x71\x75\x65\x20\x70\x72\x65\x6E\x61\x6E\x74\x20\x65\x6E\x20\x63\x68\x61\x72\x67\x65\x20\x53\x68\x61\x64\x65\x72\x20\x4D\x6F\x64\x65\x6C\x20\x33\x2E\x30\x20\x6F\x75\x20\x70\x6C\x75\x73\x20\x72\xE9\x63\x65\x6E\x74\x2E\x5C\x6E\x56\x6F\x74\x72\x65\x20\x63\x61\x72\x74\x65\x20\x6E\x65\x20\x72\x65\x6D\x70\x6C\x69\x74\x20\x70\x61\x73\x20\x63\x65\x74\x74\x65\x20\x63\x6F\x6E\x64\x69\x74\x69\x6F\x6E\x2E\x5C\x6E\x56\x6F\x75\x73\x20\x72\x69\x73\x71\x75\x65\x7A\x20\x64\x65\x73\x20\xE9\x63\x72\x61\x6E\x73\x20\x6E\x6F\x69\x72\x73\x2C\x20\x64\x65\x73\x20\x64\xE9\x66\x61\x75\x74\x73\x20\x64\x65\x20\x74\x72\x61\x6E\x73\x70\x61\x72\x65\x6E\x63\x65\x20\x65\x74\x20\x64\x65\x73\x20\x62\x6C\x6F\x63\x61\x67\x65\x73\x2E\x5C\x6E\x28\x43\x61\x72\x74\x65\x20\x67\x72\x61\x70\x68\x69\x71\x75\x65\x20\x3A\x20\x25\x73\x29\x5C\x6E\x5C\x6E\x43\x6F\x6E\x74\x69\x6E\x75\x65\x72\x20\x3F"); // STARTUP_ERROR4
static_assert(fraGameText[56] == "\x56\xE9\x72\x69\x66\x69\x63\x61\x74\x69\x6F\x6E\x20\x64\x65\x20\x6C\x61\x20\x63\x61\x72\x74\x65\x20\x67\x72\x61\x70\x68\x69\x71\x75\x65"); // STARTUP_ERROR5
static_assert(fraGameText[57] == "\x4C\x65\x20\x63\x6F\x6D\x62\x61\x74\x20\x61\x20\x64\x75\x72\xE9\x20\x74\x72\x6F\x70\x20\x6C\x6F\x6E\x67\x74\x65\x6D\x70\x73\x20\x70\x6F\x75\x72\x20\x65\x6E\x72\x65\x67\x69\x73\x74\x72\x65\x72\x20\x6C\x65\x20\x72\x65\x70\x6C\x61\x79\x2E"); // WINNERDEMO_MENU1
static_assert(fraGameText[58] == "\x52\x65\x70\x6C\x61\x79\x20\xAB\x20\x25\x73\x20\xBB\x20\x73\x61\x75\x76\x65\x67\x61\x72\x64\xE9\x2E"); // WINNERDEMO_MENU2
static_assert(fraGameText[59] == "\xC9\x63\x68\x65\x63\x20\x64\x65\x20\x6C\x61\x20\x73\x61\x75\x76\x65\x67\x61\x72\x64\x65\x20\x64\x75\x20\x72\x65\x70\x6C\x61\x79\x2E"); // WINNERDEMO_MENU3
static_assert(fraGameText[60] == "\x52\x65\x70\x6C\x61\x79\x20\x73\x61\x75\x76\x65\x67\x61\x72\x64\xE9\x20\x64\x61\x6E\x73\x20\xAB\x20\x25\x73\x20\xBB\x2E"); // WINNERDEMO_MENU4
static_assert(fraGameText[61] == "\x54\x65\x72\x6D\x69\x6E\x65\x72\x20\x6C\x65\x20\x63\x6F\x6D\x62\x61\x74\x20\x65\x74\x20\x72\x65\x76\x65\x6E\x69\x72\x20\x61\x75\x20\x6D\x65\x6E\x75\x20\x64\x65\x73\x20\x63\x6F\x6D\x62\x61\x74\x73\x20\x65\x6E\x20\x6C\x69\x67\x6E\x65\x20\x3F"); // WINNERDEMO_MENU5
static_assert(fraGameText[62] == "\x52\x65\x76\x65\x6E\x69\x72\x20\x61\x75\x20\x6D\x65\x6E\x75\x20\x64\x65\x73\x20\x63\x6F\x6D\x62\x61\x74\x73\x20\x65\x6E\x20\x6C\x69\x67\x6E\x65\x20\x3F"); // WINNERDEMO_MENU6
static_assert(fraGameText[63] == "\x52\x65\x76\x65\x6E\x69\x72\x20\x61\x75\x20\x6D\x65\x6E\x75\x20\x70\x72\x69\x6E\x63\x69\x70\x61\x6C\x20\x3F"); // CHARASELECT_RETURN_MAIN
static_assert(fraGameText[64] == "\x52\x65\x76\x65\x6E\x69\x72\x20\xE0\x20\x6C\x27\xE9\x63\x72\x61\x6E\x20\x74\x69\x74\x72\x65\x20\x3F"); // GAMEMENU_RETURN_TITLE
static_assert(fraGameText[65] == "\x51\x75\x69\x74\x74\x65\x72\x20\x6C\x65\x20\x6A\x65\x75\x20\x3F"); // GAMEMENU_RETURN_END
static_assert(fraGameText[66] == "\x41\x70\x70\x75\x79\x65\x7A\x20\x73\x75\x72\x20\x75\x6E\x65\x20\x74\x6F\x75\x63\x68\x65"); // KEYSETTING_PRESS_KEY
static_assert(fraGameText[67] == "\x5C\x40\x43\x4F\x4C\x4F\x52\x40\x3C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x2C\x30\x3E\x61\x61\x61\x61\x5C\x40\x43\x4F\x4C\x4F\x52\x40\x3C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x3E\x41\x70\x70\x75\x79\x65\x7A\x20\x73\x75\x72\x20\x75\x6E\x65\x20\x74\x6F\x75\x63\x68\x65\x5C\x6E\x5B\x42\x41\x43\x4B\x5D\x20\x70\x6F\x75\x72\x20\x65\x66\x66\x61\x63\x65\x72\x20\x6C\x27\x61\x66\x66\x65\x63\x74\x61\x74\x69\x6F\x6E"); // KEYSETTING_PRESS_BUTTON
static_assert(fraGameText[68] == "\x53\x75\x70\x70\x72\x69\x6D\x65\x72\x20\x63\x65\x20\x72\x65\x70\x6C\x61\x79\x20\x3F"); // REPLAYLIST_DELETE
static_assert(fraGameText[69] == "\x56\x61\x6C\x69\x64\x65\x72\x20\x3A\x20\x6C\x69\x72\x65\x20\x2F\x20\x41\x6E\x6E\x75\x6C\x65\x72\x20\x3A\x20\x72\x65\x74\x6F\x75\x72\x20\x2F\x20\x53\x54\x41\x52\x54\x20\x3A\x20\x73\x75\x70\x70\x72\x69\x6D\x65\x72"); // REPLAYLIST_GUIDE
static_assert(fraGameText[70] == "\x49\x6E\x69\x74\x69\x61\x6C\x69\x73\x61\x74\x69\x6F\x6E\x2E\x2E\x2E"); // NET_MESSAGE_INIT
static_assert(fraGameText[71] == "\x54\xE9\x6C\xE9\x63\x68\x61\x72\x67\x65\x6D\x65\x6E\x74\x2E\x2E\x2E"); // NET_MESSAGE_INITDOWNLOAD
static_assert(fraGameText[72] == "\x45\x6E\x76\x6F\x69\x2E\x2E\x2E"); // NET_MESSAGE_INITUPLOAD
static_assert(fraGameText[73] == "\x52\x65\x63\x68\x65\x72\x63\x68\x65\x2E\x2E\x2E"); // NET_MESSAGE_SEARCH
static_assert(fraGameText[74] == "\x4D\x65\x73\x75\x72\x65\x20\x64\x65\x20\x6C\x61\x20\x6C\x61\x74\x65\x6E\x63\x65\x2E\x2E\x2E"); // NET_MESSAGE_RTTCHECKING
static_assert(fraGameText[75] == "\x43\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x2E\x2E\x2E"); // NET_MESSAGE_CONNECT
static_assert(fraGameText[76] == "\x43\x72\xE9\x61\x74\x69\x6F\x6E\x20\x64\x75\x20\x73\x61\x6C\x6F\x6E\x2E\x2E\x2E"); // NET_MESSAGE_CREATE
static_assert(fraGameText[77] == "\x52\x65\x63\x68\x65\x72\x63\x68\x65\x20\x64\x27\x61\x64\x76\x65\x72\x73\x61\x69\x72\x65\x2E\x2E\x2E"); // NET_MESSAGE_MATCHING
static_assert(fraGameText[78] == "\x41\x6E\x6E\x75\x6C\x61\x74\x69\x6F\x6E\x2E\x2E\x2E"); // NET_MESSAGE_CANCEL
static_assert(fraGameText[79] == "\x53\x79\x6E\x63\x68\x72\x6F\x6E\x69\x73\x61\x74\x69\x6F\x6E\x2E\x2E\x2E"); // NET_MESSAGE_SYNC
static_assert(fraGameText[80] == "\x43\x6F\x6D\x6D\x75\x6E\x69\x63\x61\x74\x69\x6F\x6E\x2E\x2E\x2E"); // NET_MESSAGE_SERVERCONNECT
static_assert(fraGameText[81] == "\x45\x6E\x76\x6F\x69\x20\x64\x75\x20\x72\x65\x70\x6C\x61\x79\x2E\x2E\x2E"); // NET_MESSAGE_REPLAYUPLOADING
static_assert(fraGameText[82] == "\x54\xE9\x6C\xE9\x63\x68\x61\x72\x67\x65\x6D\x65\x6E\x74\x20\x64\x75\x20\x72\x65\x70\x6C\x61\x79\x2E\x2E\x2E"); // NET_MESSAGE_REPLAYDOWNLOADING
static_assert(fraGameText[83] == "\x41\x64\x76\x65\x72\x73\x61\x69\x72\x65\x20\x74\x72\x6F\x75\x76\xE9\x2E"); // NET_MESSAGE_MATCHING_SUCCESS
static_assert(fraGameText[84] == "\xC9\x63\x68\x65\x63\x20\x64\x65\x20\x6C\x27\x69\x6E\x69\x74\x69\x61\x6C\x69\x73\x61\x74\x69\x6F\x6E\x20\x64\x75\x20\x72\xE9\x73\x65\x61\x75\x2E"); // NET_MESSAGE_ERROR_INIT
static_assert(fraGameText[85] == "\x43\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x61\x75\x20\x73\x65\x72\x76\x65\x75\x72\x20\x53\x74\x65\x61\x6D\x20\x70\x65\x72\x64\x75\x65\x2E\x5C\x6E\x52\x65\x74\x6F\x75\x72\x20\x61\x75\x20\x6D\x65\x6E\x75\x20\x70\x72\x69\x6E\x63\x69\x70\x61\x6C\x2E"); // NET_MESSAGE_ERROR_DISCONNECT
static_assert(fraGameText[86] == "\x4C\x65\x20\x63\x6F\x6E\x74\x72\xF4\x6C\x65\x20\x70\x61\x72\x65\x6E\x74\x61\x6C\x20\x64\x65\x20\x76\x6F\x74\x72\x65\x20\x63\x6F\x6D\x70\x74\x65\x5C\x6E\x62\x6C\x6F\x71\x75\x65\x20\x6C\x27\x61\x63\x63\xE8\x73\x20\x61\x75\x78\x20\x73\x65\x72\x76\x69\x63\x65\x73\x20\x65\x6E\x20\x6C\x69\x67\x6E\x65\x2E"); // NET_MESSAGE_ERROR_RATING_AGE
static_assert(fraGameText[87] == "\x45\x72\x72\x65\x75\x72\x20\xE0\x20\x6C\x61\x20\x63\x72\xE9\x61\x74\x69\x6F\x6E\x20\x64\x75\x20\x73\x61\x6C\x6F\x6E\x2E"); // NET_MESSAGE_ERROR_CREATE
static_assert(fraGameText[88] == "\x4E\x6F\x6D\x20\x64\x65\x20\x73\x61\x6C\x6F\x6E\x20\x69\x6E\x61\x70\x70\x72\x6F\x70\x72\x69\xE9\x2E"); // NET_MESSAGE_ERROR_SESSIONNAME
static_assert(fraGameText[89] == "\x41\x75\x63\x75\x6E\x20\x61\x64\x76\x65\x72\x73\x61\x69\x72\x65\x20\x74\x72\x6F\x75\x76\xE9\x2E"); // NET_MESSAGE_ERROR_MATCHING
static_assert(fraGameText[90] == "\x45\x72\x72\x65\x75\x72\x20\x6C\x6F\x72\x73\x20\x64\x65\x20\x6C\x61\x20\x72\x65\x63\x68\x65\x72\x63\x68\x65\x20\x64\x65\x20\x73\x61\x6C\x6F\x6E\x73\x2E"); // NET_MESSAGE_ERROR_SEARCH
static_assert(fraGameText[91] == "\x4C\x61\x20\x71\x75\x61\x6C\x69\x74\xE9\x20\x64\x65\x20\x76\x6F\x74\x72\x65\x20\x63\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x65\x73\x74\x20\x69\x6E\x73\x75\x66\x66\x69\x73\x61\x6E\x74\x65\x20\x70\x6F\x75\x72\x20\x63\x65\x20\x73\x61\x6C\x6F\x6E\x2E"); // NET_MESSAGE_ERROR_RTTFILTER
static_assert(fraGameText[92] == "\x43\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x61\x75\x20\x73\x61\x6C\x6F\x6E\x20\x69\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x2E"); // NET_MESSAGE_ERROR_CONNECT
static_assert(fraGameText[93] == "\x43\x65\x20\x73\x61\x6C\x6F\x6E\x20\x65\x73\x74\x20\x63\x6F\x6D\x70\x6C\x65\x74\x2E"); // NET_MESSAGE_ERROR_OVER
static_assert(fraGameText[94] == "\x56\x65\x72\x73\x69\x6F\x6E\x73\x20\x64\x75\x20\x6A\x65\x75\x20\x69\x6E\x63\x6F\x6D\x70\x61\x74\x69\x62\x6C\x65\x73\x2E\x20\x43\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x69\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x2E"); // NET_MESSAGE_ERROR_VERSION
static_assert(fraGameText[95] == "\x56\x65\x72\x73\x69\x6F\x6E\x20\x69\x6E\x63\x6F\x6D\x70\x61\x74\x69\x62\x6C\x65\x2E\x20\x49\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x20\x64\x65\x20\x6C\x69\x72\x65\x20\x63\x65\x20\x72\x65\x70\x6C\x61\x79\x2E"); // NET_MESSAGE_ERROR_REPLAYVERSION
static_assert(fraGameText[96] == "\x43\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x70\x65\x72\x64\x75\x65\x20\x6F\x75\x20\x61\x75\x63\x75\x6E\x65\x20\x72\xE9\x70\x6F\x6E\x73\x65\x20\x64\x65\x20\x6C\x27\x61\x64\x76\x65\x72\x73\x61\x69\x72\x65\x2E"); // NET_MESSAGE_ERROR_RANKMATCH_LOSTBATTELER
static_assert(fraGameText[97] == "\x43\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x61\x76\x65\x63\x20\x6C\x27\x61\x64\x76\x65\x72\x73\x61\x69\x72\x65\x20\x70\x65\x72\x64\x75\x65\x2E"); // NET_MESSAGE_ERROR_RANKMATCH_LEAVEBATTELER
static_assert(fraGameText[98] == "\x43\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x70\x65\x72\x64\x75\x65\x20\x6F\x75\x20\x61\x75\x63\x75\x6E\x65\x20\x72\xE9\x70\x6F\x6E\x73\x65\x20\x64\x65\x20\x6C\x27\x68\xF4\x74\x65\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_HOSTLOST
static_assert(fraGameText[99] == "\x4C\x27\x68\xF4\x74\x65\x20\x76\x6F\x75\x73\x20\x61\x20\x65\x78\x63\x6C\x75\x20\x64\x75\x20\x73\x61\x6C\x6F\x6E\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_KICKED
static_assert(fraGameText[100] == "\x4C\x65\x20\x73\x61\x6C\x6F\x6E\x20\x61\x20\xE9\x74\xE9\x20\x66\x65\x72\x6D\xE9\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_BREAKUP
static_assert(fraGameText[101] == "\x43\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x61\x76\x65\x63\x20\x6C\x27\x61\x64\x76\x65\x72\x73\x61\x69\x72\x65\x20\x70\x65\x72\x64\x75\x65\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_LEAVEBATTELER
static_assert(fraGameText[102] == "\x4C\x61\x74\x65\x6E\x63\x65\x20\x65\x78\x63\x65\x73\x73\x69\x76\x65\x2E\x20\x43\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\xE0\x20\x6C\x27\x68\xF4\x74\x65\x20\x70\x65\x72\x64\x75\x65\x2E\x5C\x6E\x46\x69\x6E\x20\x64\x75\x20\x6D\x6F\x64\x65\x20\x73\x70\x65\x63\x74\x61\x74\x65\x75\x72\x2E\x20\x52\x65\x74\x6F\x75\x72\x20\x61\x75\x20\x6D\x65\x6E\x75\x20\x65\x6E\x20\x6C\x69\x67\x6E\x65\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_SPECTATE_OVER
static_assert(fraGameText[103] == "\x4C\x27\xE9\x74\x61\x74\x20\x64\x65\x20\x63\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x64\x75\x20\x6A\x6F\x75\x65\x75\x72\x20\x61\x20\x63\x68\x61\x6E\x67\xE9\x2E\x5C\x6E\x52\x65\x74\x6F\x75\x72\x20\xE0\x20\x6C\x27\xE9\x63\x72\x61\x6E\x20\x74\x69\x74\x72\x65\x2E"); // NET_MESSAGE_ERROR_SIGNCHANGE
static_assert(fraGameText[104] == "\x49\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x20\x64\x65\x20\x63\x68\x61\x72\x67\x65\x72\x20\x6C\x65\x20\x63\x6C\x61\x73\x73\x65\x6D\x65\x6E\x74\x2E"); // NET_MESSAGE_ERROR_WEEKRANK
static_assert(fraGameText[105] == "\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\x65\x73\x74\x20\x64\xE9\x73\x61\x63\x74\x69\x76\xE9\x2E"); // NET_MESSAGE_CLOUD_ERROR_00
static_assert(fraGameText[106] == "\x43\x65\x20\x6A\x6F\x75\x65\x75\x72\x20\x6E\x27\x61\x20\x70\x61\x73\x20\x61\x63\x74\x69\x76\xE9\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x2E"); // NET_MESSAGE_CLOUD_ERROR_01
static_assert(fraGameText[107] == "\x53\x69\x20\x76\x6F\x75\x73\x20\x6D\x6F\x64\x69\x66\x69\x65\x7A\x20\x6C\x65\x73\x20\x70\x61\x72\x61\x6D\xE8\x74\x72\x65\x73\x20\x64\x65\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x2C\x5C\x6E\x71\x75\x69\x74\x74\x65\x7A\x20\x6C\x65\x20\x6D\x6F\x64\x65\x20\x65\x6E\x20\x6C\x69\x67\x6E\x65\x2C\x20\x70\x75\x69\x73\x20\x72\x65\x6C\x61\x6E\x63\x65\x7A\x2D\x6C\x65\x2E"); // NET_MESSAGE_CLOUD
static_assert(fraGameText[108] == "\x41\x63\x74\x69\x76\x65\x7A\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\x64\x61\x6E\x73\x20\x6C\x65\x73\x20\x70\x61\x72\x61\x6D\xE8\x74\x72\x65\x73\x2E"); // NET_MESSAGE_RANK_CLOUD
static_assert(fraGameText[109] == "\x49\x6C\x20\x65\x73\x74\x20\x63\x6F\x6E\x73\x65\x69\x6C\x6C\xE9\x20\x64\x27\x61\x63\x74\x69\x76\x65\x72\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\x64\x61\x6E\x73\x20\x6C\x65\x73\x20\x70\x61\x72\x61\x6D\xE8\x74\x72\x65\x73\x2E"); // NET_MESSAGE_PLAYER_CLOUD
static_assert(fraGameText[110] == "\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\x64\xE9\x73\x61\x63\x74\x69\x76\xE9\x2E\x20\x52\xE9\x73\x75\x6C\x74\x61\x74\x73\x20\x6E\x6F\x6E\x20\x65\x6E\x72\x65\x67\x69\x73\x74\x72\xE9\x73\x2E"); // NET_MESSAGE_RESULT_CLOUD
static_assert(fraGameText[111] == "\x50\x72\x6F\x66\x69\x6C\x20\x69\x6E\x74\x72\x6F\x75\x76\x61\x62\x6C\x65\x2E\x20\x45\x6E\x20\x63\x72\xE9\x65\x72\x20\x75\x6E\x20\x3F"); // NET_MESSAGE_ASK_INFO_CREATE
static_assert(fraGameText[112] == "\x43\x68\x61\x72\x67\x65\x6D\x65\x6E\x74\x20\x64\x75\x20\x70\x72\x6F\x66\x69\x6C\x20\x69\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x2E\x20\x52\xE9\x65\x73\x73\x61\x79\x65\x72\x20\x3F"); // NET_MESSAGE_ASK_INFO_RETRY
static_assert(fraGameText[113] == "\x43\x72\xE9\x65\x72\x20\x75\x6E\x20\x6E\x6F\x75\x76\x65\x61\x75\x20\x70\x72\x6F\x66\x69\x6C\x20\x65\x66\x66\x61\x63\x65\x72\x61\x20\x76\x6F\x73\x20\x64\x6F\x6E\x6E\xE9\x65\x73\x20\x61\x63\x74\x75\x65\x6C\x6C\x65\x73\x2E\x20\x43\x6F\x6E\x74\x69\x6E\x75\x65\x72\x20\x3F"); // NET_MESSAGE_ASK_INFO_RECREATE
static_assert(fraGameText[114] == "\x50\x72\x6F\x66\x69\x6C\x20\x74\x72\x6F\x75\x76\xE9\x20\x73\x75\x72\x20\x6C\x65\x20\x73\x65\x72\x76\x65\x75\x72\x2E\x20\x4C\x65\x20\x72\x65\x73\x74\x61\x75\x72\x65\x72\x20\x3F"); // NET_MESSAGE_ASK_INFO_RESTORE
static_assert(fraGameText[115] == "\x52\x65\x76\x65\x6E\x69\x72\x20\x61\x75\x20\x6D\x65\x6E\x75\x20\x70\x72\x69\x6E\x63\x69\x70\x61\x6C\x20\x3F"); // NET_MESSAGE_ASK_INFO_RETURN
static_assert(fraGameText[116] == "\x53\x61\x75\x76\x65\x67\x61\x72\x64\x65\x72\x20\x63\x65\x20\x72\x65\x70\x6C\x61\x79\x20\x3F"); // NET_MESSAGE_ASK_REPLAYSAVE
static_assert(fraGameText[117] == "\x54\xE9\x6C\xE9\x63\x68\x61\x72\x67\x65\x72\x20\x6C\x65\x20\x72\x65\x70\x6C\x61\x79\x20\x64\x65\x20\x63\x65\x20\x6A\x6F\x75\x65\x75\x72\x20\x3F"); // NET_MESSAGE_ASK_REPLAYDOWNLOAD
static_assert(fraGameText[118] == "\x51\x75\x69\x74\x74\x65\x72\x20\x6C\x65\x20\x73\x61\x6C\x6F\x6E\x20\x3F"); // NET_MESSAGE_ASK_OUTROOM
static_assert(fraGameText[119] == "\x46\x65\x72\x6D\x65\x72\x20\x6C\x65\x20\x73\x61\x6C\x6F\x6E\x20\x3F"); // NET_MESSAGE_ASK_OUTROOMFORHOST
static_assert(fraGameText[120] == "\x45\x78\x63\x6C\x75\x72\x65\x20\x63\x65\x20\x6A\x6F\x75\x65\x75\x72\x20\x64\x75\x20\x73\x61\x6C\x6F\x6E\x20\x3F"); // NET_MESSAGE_ASK_KICK
static_assert(fraGameText[121] == "\x41\x74\x74\x65\x6E\x64\x72\x65\x20\x75\x6E\x20\x61\x64\x76\x65\x72\x73\x61\x69\x72\x65\x20\x65\x6E\x20\x6D\x6F\x64\x65\x20\x65\x6E\x74\x72\x61\xEE\x6E\x65\x6D\x65\x6E\x74\x20\x3F"); // NET_MESSAGE_ASK_TRAININGWAIT
static_assert(fraGameText[122] == "\x55\x6E\x20\x6A\x6F\x75\x65\x75\x72\x20\x76\x6F\x75\x73\x20\x61\x20\x72\x65\x6A\x6F\x69\x6E\x74\x2E\x20\x52\x65\x76\x65\x6E\x65\x7A\x20\x61\x75\x20\x73\x61\x6C\x6F\x6E\x2E"); // NET_MESSAGE_PLAYERCOMING
static_assert(fraGameText[123] == "\x41\x75\x63\x75\x6E\x20\x73\x61\x6C\x6F\x6E\x20\x74\x72\x6F\x75\x76\xE9\x2E"); // NET_MESSAGE_ROOMZERO
static_assert(fraGameText[124] == "\x56\x6F\x75\x73\x20\x61\x6C\x6C\x65\x7A\x20\x71\x75\x69\x74\x74\x65\x72\x20\x6C\x61\x20\x70\x61\x72\x74\x69\x65\x20\x70\x6F\x75\x72\x20\x72\x65\x6A\x6F\x69\x6E\x64\x72\x65\x20\x6C\x65\x20\x73\x61\x6C\x6F\x6E\x20\x6F\xF9\x20\x6C\x27\x6F\x6E\x20\x76\x6F\x75\x73\x20\x69\x6E\x76\x69\x74\x65\x2E\x5C\x6E\x56\x6F\x74\x72\x65\x20\x70\x72\x6F\x67\x72\x65\x73\x73\x69\x6F\x6E\x20\x6E\x65\x20\x73\x65\x72\x61\x20\x70\x61\x73\x20\x73\x61\x75\x76\x65\x67\x61\x72\x64\xE9\x65\x2E"); // NET_MESSAGE_INVITE
static_assert(fraGameText[125] == "\x4F\x70\xE9\x72\x61\x74\x69\x6F\x6E\x20\x65\x6E\x20\x63\x6F\x75\x72\x73\x2E\x20\x49\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x20\x64\x27\x61\x63\x63\x65\x70\x74\x65\x72\x20\x6C\x27\x69\x6E\x76\x69\x74\x61\x74\x69\x6F\x6E\x2E"); // NET_MESSAGE_INVITE_ERROR
static_assert(fraGameText[126] == "\x56\x6F\x75\x73\x20\xEA\x74\x65\x73\x20\x64\xE9\x6A\xE0\x20\x65\x6E\x20\x73\x65\x73\x73\x69\x6F\x6E\x2E\x20\x49\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x20\x64\x27\x61\x63\x63\x65\x70\x74\x65\x72\x20\x6C\x27\x69\x6E\x76\x69\x74\x61\x74\x69\x6F\x6E\x2E"); // NET_MESSAGE_INVITE_SESSIONDOING
static_assert(fraGameText[127] == "\x4D\x69\x73\x65\x20\xE0\x20\x6A\x6F\x75\x72\x20\x64\x75\x20\x70\x72\x6F\x66\x69\x6C\x20\x69\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x2E"); // NET_MESSAGE_ERROR_INFOUPDATE
static_assert(fraGameText[128] == "\x52\xE9\x65\x73\x73\x61\x79\x65\x72\x20\x3F"); // NET_MESSAGE_SCOREUP_ASK_RETRY
static_assert(fraGameText[129] == "\x45\x6E\x76\x6F\x79\x65\x72\x20\x76\x6F\x74\x72\x65\x20\x73\x63\x6F\x72\x65\x20\x61\x75\x20\x73\x65\x72\x76\x65\x75\x72\x20\x3F\x5C\x6E\x28\x53\x65\x75\x6C\x73\x20\x6C\x65\x73\x20\x6E\x6F\x75\x76\x65\x61\x75\x78\x20\x72\x65\x63\x6F\x72\x64\x73\x20\x70\x65\x72\x73\x6F\x6E\x6E\x65\x6C\x73\x20\x73\x6F\x6E\x74\x20\x63\x6C\x61\x73\x73\xE9\x73\x2E\x29"); // NET_MESSAGE_SCOREUP_UPLOAD
static_assert(fraGameText[130] == "\x45\x6E\x76\x6F\x69\x20\x64\x75\x20\x73\x63\x6F\x72\x65\x2E\x2E\x2E"); // NET_MESSAGE_SCOREUP_SERVER_ACCESS
static_assert(fraGameText[131] == "\xC9\x63\x68\x65\x63\x20\x64\x65\x20\x6C\x27\x65\x6E\x76\x6F\x69\x20\x64\x75\x20\x73\x63\x6F\x72\x65\x2E"); // NET_MESSAGE_SCOREUP_ERROR_UPLOAD
static_assert(fraGameText[132] == "\x43\x68\x61\x72\x67\x65\x6D\x65\x6E\x74\x2E\x2E\x2E"); // NET_MESSAGE_RANKING_GET
static_assert(fraGameText[133] == "\x54\x65\x73\x74\x20\x64\x65\x20\x63\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x61\x76\x65\x63\x20\x6C\x27\x61\x64\x76\x65\x72\x73\x61\x69\x72\x65\x2E\x20\x56\x65\x75\x69\x6C\x6C\x65\x7A\x20\x70\x61\x74\x69\x65\x6E\x74\x65\x72\x2E"); // NET_MESSAGE_CONNECT_CHECK
static_assert(spaGameText[0] == "\x43\x6F\x6D\x62\x6F"); // TRAINING_COMBO
static_assert(spaGameText[1] == "\x44\x61\xF1\x6F"); // TRAINING_DAMAGE
static_assert(spaGameText[2] == "\x44\x61\xF1\x6F\x20\x56\x53"); // TRAINING_VS_DAMAGE
static_assert(spaGameText[3] == "\x45\x73\x63\x61\x6C\x61\x64\x6F"); // TRAINING_HOSEI
static_assert(spaGameText[4] == "\x50\x65\x6E\x61\x6C\x2E\x20\x64\x65\x20\x52\x65\x76\x65\x72\x73\x65\x20\x42\x65\x61\x74"); // TRAINING_PENALTY
static_assert(spaGameText[5] == "\x49\x6E\x76\x75\x6C\x6E\x2E\x20\x61\x20\x67\x6F\x6C\x70\x65\x73"); // TRAINING_DAGEKI_MUTEKI
static_assert(spaGameText[6] == "\x49\x6E\x76\x75\x6C\x6E\x2E\x20\x61\x20\x61\x67\x61\x72\x72\x65\x73"); // TRAINING_NAGE_MUTEKI
static_assert(spaGameText[7] == "\x53\x69\x6E\x20\x7A\x6F\x6E\x61\x20\x76\x75\x6C\x6E\x65\x72\x61\x62\x6C\x65"); // TRAINING_YARARE
static_assert(spaGameText[8] == "\x53\x75\x70\x65\x72\x61\x72\x6D\x61\x64\x75\x72\x61"); // TRAINING_ARMOR
static_assert(spaGameText[9] == "\x53\x75\x70\x65\x72\x61\x72\x6D\x61\x64\x75\x72\x61\x20\x61\x63\x74\x69\x76\x61"); // TRAINING_ARMOR_ON
static_assert(spaGameText[10] == "\xBF\x42\x6F\x72\x72\x61\x72\x20\x6C\x61\x20\x67\x72\x61\x62\x61\x63\x69\xF3\x6E\x20\x64\x65\x20\x6C\x61\x20\x72\x61\x6E\x75\x72\x61\x20\x25\x64\x3F"); // TRAINING_REPLAY_INIT
static_assert(spaGameText[11] == "\x4C\x61\x20\x72\x61\x6E\x75\x72\x61\x20\x25\x64\x20\x79\x61\x20\x74\x69\x65\x6E\x65\x20\x75\x6E\x61\x20\x67\x72\x61\x62\x61\x63\x69\xF3\x6E\x2E\x20\xBF\x53\x6F\x62\x72\x65\x73\x63\x72\x69\x62\x69\x72\x6C\x61\x3F"); // TRAINING_REPLAY_WRITE
static_assert(spaGameText[12] == "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x20\x65\x6C\x65\x67\x69\x72\x20\x70\x65\x72\x73\x6F\x6E\x61\x6A\x65\x3F"); // TRAINING_RETURN_CHARA
static_assert(spaGameText[13] == "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x6C\x20\x6D\x65\x6E\xFA\x20\x70\x72\x69\x6E\x63\x69\x70\x61\x6C\x3F"); // TRAINING_RETURN_MAIN
static_assert(spaGameText[14] == "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x6C\x20\x6D\x65\x6E\xFA\x20\x64\x65\x20\x63\x6F\x6D\x62\x61\x74\x65\x20\x65\x6E\x20\x6C\xED\x6E\x65\x61\x3F"); // BATTLE_RETURN_NET
static_assert(spaGameText[15] == "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x6C\x20\x6D\x65\x6E\xFA\x20\x70\x72\x69\x6E\x63\x69\x70\x61\x6C\x3F"); // BATTLE_RETURN_MAIN
static_assert(spaGameText[16] == "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x20\x65\x6C\x65\x67\x69\x72\x20\x70\x65\x72\x73\x6F\x6E\x61\x6A\x65\x3F"); // BATTLE_RETURN_CHARA
static_assert(spaGameText[17] == "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x20\x6C\x61\x20\x73\x65\x6C\x65\x63\x63\x69\xF3\x6E\x20\x64\x65\x20\x72\x65\x70\x65\x74\x69\x63\x69\x6F\x6E\x65\x73\x3F"); // BATTLE_RETURN_REPLAY
static_assert(spaGameText[18] == "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x6C\x20\x6D\x65\x6E\xFA\x20\x65\x6E\x20\x6C\xED\x6E\x65\x61\x3F"); // BATTLE_RETURN_RANK
static_assert(spaGameText[19] == "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x20\x6C\x61\x20\x73\x61\x6C\x61\x3F"); // BATTLE_RETURN_PLAYER
static_assert(spaGameText[20] == "\x46\x61\x6D\x69\x6C\x69\x61\x20\x64\x65\x20\x64\x69\x72\x65\x63\x63\x69\x6F\x6E\x65\x73\x20\x6E\x6F\x20\x63\x6F\x6D\x70\x61\x74\x69\x62\x6C\x65\x2E"); // NETWORK_ERROR1
static_assert(spaGameText[21] == "\x4E\x6F\x20\x73\x65\x20\x65\x6E\x63\x6F\x6E\x74\x72\xF3\x20\x6C\x61\x20\x61\x70\x6C\x69\x63\x61\x63\x69\xF3\x6E\x20\x72\x65\x6D\x6F\x74\x61\x2E"); // NETWORK_ERROR2
static_assert(spaGameText[22] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x69\x65\x72\x6F\x6E\x20\x65\x6E\x76\x69\x61\x72\x20\x64\x61\x74\x6F\x73\x20\x61\x6C\x20\x73\x65\x72\x76\x69\x64\x6F\x72\x2E"); // NETWORK_ERROR3
static_assert(spaGameText[23] == "\x53\x65\x20\x65\x6E\x76\x69\xF3\x20\x75\x6E\x20\x62\xFA\x66\x65\x72\x20\x6E\x6F\x20\x76\xE1\x6C\x69\x64\x6F\x2E"); // NETWORK_ERROR4
static_assert(spaGameText[24] == "\x4E\x6F\x20\x73\x65\x20\x72\x65\x63\x6F\x6E\x6F\x63\x69\x65\x72\x6F\x6E\x20\x6C\x6F\x73\x20\x70\x61\x72\xE1\x6D\x65\x74\x72\x6F\x73\x2E"); // NETWORK_ERROR5
static_assert(spaGameText[25] == "\x45\x6C\x20\x73\x6F\x63\x6B\x65\x74\x20\x69\x6E\x64\x69\x63\x61\x64\x6F\x20\x79\x61\x20\x65\x73\x74\xE1\x20\x65\x6E\x20\x75\x73\x6F\x2E"); // NETWORK_ERROR6
static_assert(spaGameText[26] == "\x44\x65\x6D\x61\x73\x69\x61\x64\x6F\x73\x20\x73\x6F\x63\x6B\x65\x74\x73\x20\x61\x62\x69\x65\x72\x74\x6F\x73\x2E"); // NETWORK_ERROR7
static_assert(spaGameText[27] == "\x4D\x65\x6D\x6F\x72\x69\x61\x20\x69\x6E\x73\x75\x66\x69\x63\x69\x65\x6E\x74\x65\x2E"); // NETWORK_ERROR8
static_assert(spaGameText[28] == "\x53\x65\x20\x75\x73\xF3\x20\x75\x6E\x20\x73\x6F\x63\x6B\x65\x74\x20\x71\x75\x65\x20\x6E\x6F\x20\x65\x73\x74\xE1\x20\x63\x6F\x6E\x65\x63\x74\x61\x64\x6F\x2E"); // NETWORK_ERROR9
static_assert(spaGameText[29] == "\x53\x65\x20\x61\x67\x6F\x74\xF3\x20\x65\x6C\x20\x74\x69\x65\x6D\x70\x6F\x20\x64\x65\x20\x65\x73\x70\x65\x72\x61\x2E"); // NETWORK_ERROR10
static_assert(spaGameText[30] == "\x4C\x61\x20\x64\x69\x72\x65\x63\x63\x69\xF3\x6E\x20\x63\x6F\x6E\x74\x69\x65\x6E\x65\x20\x75\x6E\x61\x20\x70\x61\x72\x74\x65\x20\x6E\x6F\x20\x76\xE1\x6C\x69\x64\x61\x2E"); // NETWORK_ERROR11
static_assert(spaGameText[31] == "\x53\x65\x20\x69\x6E\x74\x65\x72\x72\x75\x6D\x70\x69\xF3\x20\x6C\x61\x20\x63\x6F\x6E\x65\x78\x69\xF3\x6E\x2E"); // NETWORK_ERROR12
static_assert(spaGameText[32] == "\x45\x72\x72\x6F\x72\x20\x64\x65\x73\x63\x6F\x6E\x6F\x63\x69\x64\x6F\x2E"); // NETWORK_ERROR13
static_assert(spaGameText[33] == "\x41\x72\x63\x68\x69\x76\x6F\x20\x64\x65\x20\x74\x65\x78\x74\x6F\x20\x6E\x6F\x20\x63\x61\x72\x67\x61\x64\x6F\x2E"); // SCRIPT_ERROR
static_assert(spaGameText[34] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x63\x72\x65\x61\x72\x20\x65\x6C\x20\x68\x69\x6C\x6F\x20\x64\x65\x20\x65\x6A\x65\x63\x75\x63\x69\xF3\x6E\x2E"); // CHARADATA_ERROR
static_assert(spaGameText[35] == "\x42\x6F\x74\xF3\x6E\x20\x70\x61\x72\x61\x20\x6D\x6F\x76\x65\x72\x73\x65\x20\x68\x61\x63\x69\x61\x20\x61\x72\x72\x69\x62\x61\x2E"); // KEYCONFIG_UP
static_assert(spaGameText[36] == "\x42\x6F\x74\xF3\x6E\x20\x70\x61\x72\x61\x20\x6D\x6F\x76\x65\x72\x73\x65\x20\x68\x61\x63\x69\x61\x20\x61\x62\x61\x6A\x6F\x2E"); // KEYCONFIG_DOWN
static_assert(spaGameText[37] == "\x42\x6F\x74\xF3\x6E\x20\x70\x61\x72\x61\x20\x6D\x6F\x76\x65\x72\x73\x65\x20\x68\x61\x63\x69\x61\x20\x6C\x61\x20\x69\x7A\x71\x75\x69\x65\x72\x64\x61\x2E"); // KEYCONFIG_LEFT
static_assert(spaGameText[38] == "\x42\x6F\x74\xF3\x6E\x20\x70\x61\x72\x61\x20\x6D\x6F\x76\x65\x72\x73\x65\x20\x68\x61\x63\x69\x61\x20\x6C\x61\x20\x64\x65\x72\x65\x63\x68\x61\x2E"); // KEYCONFIG_RIGHT
static_assert(spaGameText[39] == "\x42\x6F\x74\xF3\x6E\x20\x70\x61\x72\x61\x20\x61\x62\x72\x69\x72\x20\x65\x6C\x20\x6D\x65\x6E\xFA\x20\x6F\x20\x70\x61\x75\x73\x61\x72\x2E"); // KEYCONFIG_PAUSE
static_assert(spaGameText[40] == "\x43\x6F\x6E\x66\x69\x72\x6D\x61\x20\x65\x6E\x20\x6C\x6F\x73\x20\x6D\x65\x6E\xFA\x73\x2E\x5C\x6E\x2A\x20\x53\x65\x20\x72\x65\x63\x6F\x6D\x69\x65\x6E\x64\x61\x20\x75\x73\x61\x72\x20\x65\x6C\x20\x6D\x69\x73\x6D\x6F\x20\x62\x6F\x74\xF3\x6E\x20\x71\x75\x65\x20\x70\x61\x72\x61\x20\x41\x2E"); // KEYCONFIG_ENTER
static_assert(spaGameText[41] == "\x43\x61\x6E\x63\x65\x6C\x61\x20\x65\x6E\x20\x6C\x6F\x73\x20\x6D\x65\x6E\xFA\x73\x2E\x5C\x6E\x2A\x20\x53\x65\x20\x72\x65\x63\x6F\x6D\x69\x65\x6E\x64\x61\x20\x75\x73\x61\x72\x20\x65\x6C\x20\x6D\x69\x73\x6D\x6F\x20\x62\x6F\x74\xF3\x6E\x20\x71\x75\x65\x20\x70\x61\x72\x61\x20\x42\x2E"); // KEYCONFIG_CANCEL
static_assert(spaGameText[42] == "\x42\x6F\x74\xF3\x6E\x20\x64\x65\x20\x61\x74\x61\x71\x75\x65\x20\x64\xE9\x62\x69\x6C\x2E"); // KEYCONFIG_A
static_assert(spaGameText[43] == "\x42\x6F\x74\xF3\x6E\x20\x64\x65\x20\x61\x74\x61\x71\x75\x65\x20\x6D\x65\x64\x69\x6F\x2E"); // KEYCONFIG_B
static_assert(spaGameText[44] == "\x42\x6F\x74\xF3\x6E\x20\x64\x65\x20\x61\x74\x61\x71\x75\x65\x20\x66\x75\x65\x72\x74\x65\x2E"); // KEYCONFIG_C
static_assert(spaGameText[45] == "\x42\x6F\x74\xF3\x6E\x20\x64\x65\x20\x53\x68\x69\x65\x6C\x64\x2E"); // KEYCONFIG_D
static_assert(spaGameText[46] == "\x42\x6F\x74\xF3\x6E\x20\x64\x65\x20\x61\x63\x63\x69\xF3\x6E\x20\x72\xE1\x70\x69\x64\x61\x2E"); // KEYCONFIG_QA
static_assert(spaGameText[47] == "\x42\x6F\x74\xF3\x6E\x20\x64\x65\x20\x66\x75\x6E\x63\x69\xF3\x6E\x20\x31\x2E\x5C\x6E\x2A\x20\x50\x75\x65\x64\x65\x73\x20\x64\x65\x6A\x61\x72\x6C\x6F\x20\x73\x69\x6E\x20\x61\x73\x69\x67\x6E\x61\x72\x2E\x5C\x6E\x2A\x20\x4E\x6F\x20\x75\x73\x65\x73\x20\x75\x6E\x20\x62\x6F\x74\xF3\x6E\x20\x61\x73\x69\x67\x6E\x61\x64\x6F\x20\x61\x20\x6F\x74\x72\x61\x20\x66\x75\x6E\x63\x69\xF3\x6E\x2E"); // KEYCONFIG_FC1
static_assert(spaGameText[48] == "\x42\x6F\x74\xF3\x6E\x20\x64\x65\x20\x66\x75\x6E\x63\x69\xF3\x6E\x20\x32\x2E\x5C\x6E\x2A\x20\x50\x75\x65\x64\x65\x73\x20\x64\x65\x6A\x61\x72\x6C\x6F\x20\x73\x69\x6E\x20\x61\x73\x69\x67\x6E\x61\x72\x2E\x5C\x6E\x2A\x20\x4E\x6F\x20\x75\x73\x65\x73\x20\x75\x6E\x20\x62\x6F\x74\xF3\x6E\x20\x61\x73\x69\x67\x6E\x61\x64\x6F\x20\x61\x20\x6F\x74\x72\x61\x20\x66\x75\x6E\x63\x69\xF3\x6E\x2E"); // KEYCONFIG_FC2
static_assert(spaGameText[49] == "\x45\x71\x75\x69\x76\x61\x6C\x65\x20\x61\x20\x70\x75\x6C\x73\x61\x72\x20\x41\x20\x79\x20\x42\x20\x61\x20\x6C\x61\x20\x76\x65\x7A\x2E\x5C\x6E\x2A\x20\x50\x75\x65\x64\x65\x73\x20\x64\x65\x6A\x61\x72\x6C\x6F\x20\x73\x69\x6E\x20\x61\x73\x69\x67\x6E\x61\x72\x2E\x5C\x6E\x2A\x20\x4E\x6F\x20\x75\x73\x65\x73\x20\x75\x6E\x20\x62\x6F\x74\xF3\x6E\x20\x61\x73\x69\x67\x6E\x61\x64\x6F\x20\x61\x20\x6F\x74\x72\x61\x20\x66\x75\x6E\x63\x69\xF3\x6E\x2E"); // KEYCONFIG_EX
static_assert(spaGameText[50] == "\x45\x72\x72\x6F\x72\x20\x64\x65\x20\x49\x44\x20\x64\x65\x20\x6C\x69\x63\x65\x6E\x63\x69\x61\x2E"); // LICENSE_ERROR
static_assert(spaGameText[51] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x6C\x65\x65\x72\x20\x65\x6C\x20\x49\x44\x20\x64\x65\x20\x6C\x69\x63\x65\x6E\x63\x69\x61\x2E\x20\x45\x6C\x20\x6A\x75\x65\x67\x6F\x20\x73\x65\x20\x63\x65\x72\x72\x61\x72\xE1\x2E"); // LICENSE_ERROR_FINISH
static_assert(spaGameText[52] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x69\x6E\x69\x63\x69\x61\x6C\x69\x7A\x61\x72\x20\x44\x69\x72\x65\x63\x74\x33\x44\x2E"); // STARTUP_ERROR1
static_assert(spaGameText[53] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x63\x61\x72\x67\x61\x72\x20\x65\x6C\x20\x61\x72\x63\x68\x69\x76\x6F\x20\x64\x65\x20\x64\x61\x74\x6F\x73\x2E\x5C\x6E\x56\x75\x65\x6C\x76\x65\x20\x61\x20\x69\x6E\x73\x74\x61\x6C\x61\x72\x20\x65\x6C\x20\x6A\x75\x65\x67\x6F\x2E"); // STARTUP_ERROR2
static_assert(spaGameText[54] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x63\x72\x65\x61\x72\x20\x65\x6C\x20\x64\x69\x73\x70\x6F\x73\x69\x74\x69\x76\x6F\x20\x44\x69\x72\x65\x63\x74\x33\x44\x2E"); // STARTUP_ERROR3
static_assert(spaGameText[55] == "\x45\x6C\x20\x6A\x75\x65\x67\x6F\x20\x72\x65\x71\x75\x69\x65\x72\x65\x20\x53\x68\x61\x64\x65\x72\x20\x4D\x6F\x64\x65\x6C\x20\x33\x2E\x30\x20\x6F\x20\x73\x75\x70\x65\x72\x69\x6F\x72\x2E\x5C\x6E\x54\x75\x20\x74\x61\x72\x6A\x65\x74\x61\x20\x67\x72\xE1\x66\x69\x63\x61\x20\x6E\x6F\x20\x63\x75\x6D\x70\x6C\x65\x20\x65\x73\x74\x65\x20\x72\x65\x71\x75\x69\x73\x69\x74\x6F\x2E\x5C\x6E\x50\x6F\x64\x72\xED\x61\x73\x20\x73\x75\x66\x72\x69\x72\x20\x62\x6C\x6F\x71\x75\x65\x6F\x73\x2C\x20\x66\x61\x6C\x6C\x6F\x73\x20\x64\x65\x20\x74\x72\x61\x6E\x73\x70\x61\x72\x65\x6E\x63\x69\x61\x20\x6F\x20\x75\x6E\x61\x20\x70\x61\x6E\x74\x61\x6C\x6C\x61\x20\x6E\x65\x67\x72\x61\x2E\x5C\x6E\x28\x54\x61\x72\x6A\x65\x74\x61\x20\x67\x72\xE1\x66\x69\x63\x61\x20\x61\x63\x74\x75\x61\x6C\x3A\x20\x25\x73\x29\x5C\x6E\x5C\x6E\xBF\x43\x6F\x6E\x74\x69\x6E\x75\x61\x72\x20\x64\x65\x20\x74\x6F\x64\x6F\x73\x20\x6D\x6F\x64\x6F\x73\x3F"); // STARTUP_ERROR4
static_assert(spaGameText[56] == "\x43\x6F\x6D\x70\x72\x6F\x62\x61\x63\x69\xF3\x6E\x20\x64\x65\x20\x6C\x61\x20\x74\x61\x72\x6A\x65\x74\x61\x20\x67\x72\xE1\x66\x69\x63\x61"); // STARTUP_ERROR5
static_assert(spaGameText[57] == "\x45\x6C\x20\x63\x6F\x6D\x62\x61\x74\x65\x20\x64\x75\x72\xF3\x20\x64\x65\x6D\x61\x73\x69\x61\x64\x6F\x20\x70\x61\x72\x61\x20\x67\x75\x61\x72\x64\x61\x72\x20\x6C\x61\x20\x72\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x2E"); // WINNERDEMO_MENU1
static_assert(spaGameText[58] == "\x52\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x20\xAB\x25\x73\xBB\x20\x67\x75\x61\x72\x64\x61\x64\x61\x2E"); // WINNERDEMO_MENU2
static_assert(spaGameText[59] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x67\x75\x61\x72\x64\x61\x72\x20\x6C\x61\x20\x72\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x2E"); // WINNERDEMO_MENU3
static_assert(spaGameText[60] == "\x52\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x20\x67\x75\x61\x72\x64\x61\x64\x61\x20\x65\x6E\x20\xAB\x25\x73\xBB\x2E"); // WINNERDEMO_MENU4
static_assert(spaGameText[61] == "\xBF\x54\x65\x72\x6D\x69\x6E\x61\x72\x20\x65\x6C\x20\x63\x6F\x6D\x62\x61\x74\x65\x20\x79\x20\x76\x6F\x6C\x76\x65\x72\x20\x61\x6C\x20\x6D\x65\x6E\xFA\x20\x65\x6E\x20\x6C\xED\x6E\x65\x61\x3F"); // WINNERDEMO_MENU5
static_assert(spaGameText[62] == "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x6C\x20\x6D\x65\x6E\xFA\x20\x64\x65\x20\x63\x6F\x6D\x62\x61\x74\x65\x20\x65\x6E\x20\x6C\xED\x6E\x65\x61\x3F"); // WINNERDEMO_MENU6
static_assert(spaGameText[63] == "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x6C\x20\x6D\x65\x6E\xFA\x20\x70\x72\x69\x6E\x63\x69\x70\x61\x6C\x3F"); // CHARASELECT_RETURN_MAIN
static_assert(spaGameText[64] == "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x20\x6C\x61\x20\x70\x61\x6E\x74\x61\x6C\x6C\x61\x20\x64\x65\x20\x74\xED\x74\x75\x6C\x6F\x3F"); // GAMEMENU_RETURN_TITLE
static_assert(spaGameText[65] == "\xBF\x53\x61\x6C\x69\x72\x20\x64\x65\x6C\x20\x6A\x75\x65\x67\x6F\x3F"); // GAMEMENU_RETURN_END
static_assert(spaGameText[66] == "\x50\x75\x6C\x73\x61\x20\x6C\x61\x20\x74\x65\x63\x6C\x61\x20\x71\x75\x65\x20\x71\x75\x69\x65\x72\x61\x73\x20\x61\x73\x69\x67\x6E\x61\x72\x2E"); // KEYSETTING_PRESS_KEY
static_assert(spaGameText[67] == "\x5C\x40\x43\x4F\x4C\x4F\x52\x40\x3C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x2C\x30\x3E\x61\x61\x5C\x40\x43\x4F\x4C\x4F\x52\x40\x3C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x3E\x50\x75\x6C\x73\x61\x20\x65\x6C\x20\x62\x6F\x74\xF3\x6E\x20\x71\x75\x65\x20\x71\x75\x69\x65\x72\x61\x73\x20\x61\x73\x69\x67\x6E\x61\x72\x2E\x5C\x6E\x5B\x42\x41\x43\x4B\x5D\x20\x70\x61\x72\x61\x20\x62\x6F\x72\x72\x61\x72\x20\x6C\x61\x20\x61\x73\x69\x67\x6E\x61\x63\x69\xF3\x6E"); // KEYSETTING_PRESS_BUTTON
static_assert(spaGameText[68] == "\xBF\x45\x6C\x69\x6D\x69\x6E\x61\x72\x20\x65\x73\x74\x65\x20\x61\x72\x63\x68\x69\x76\x6F\x20\x64\x65\x20\x72\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x3F"); // REPLAYLIST_DELETE
static_assert(spaGameText[69] == "\x43\x6F\x6E\x66\x69\x72\x6D\x61\x72\x3A\x20\x56\x65\x72\x20\x20\x43\x61\x6E\x63\x65\x6C\x61\x72\x3A\x20\x56\x6F\x6C\x76\x65\x72\x20\x20\x53\x54\x41\x52\x54\x3A\x20\x45\x6C\x69\x6D\x69\x6E\x61\x72"); // REPLAYLIST_GUIDE
static_assert(spaGameText[70] == "\x49\x6E\x69\x63\x69\x61\x6C\x69\x7A\x61\x6E\x64\x6F\x2E\x2E\x2E"); // NET_MESSAGE_INIT
static_assert(spaGameText[71] == "\x44\x65\x73\x63\x61\x72\x67\x61\x6E\x64\x6F\x2E\x2E\x2E"); // NET_MESSAGE_INITDOWNLOAD
static_assert(spaGameText[72] == "\x53\x75\x62\x69\x65\x6E\x64\x6F\x2E\x2E\x2E"); // NET_MESSAGE_INITUPLOAD
static_assert(spaGameText[73] == "\x42\x75\x73\x63\x61\x6E\x64\x6F\x2E\x2E\x2E"); // NET_MESSAGE_SEARCH
static_assert(spaGameText[74] == "\x4D\x69\x64\x69\x65\x6E\x64\x6F\x20\x6C\x61\x20\x6C\x61\x74\x65\x6E\x63\x69\x61\x2E\x2E\x2E"); // NET_MESSAGE_RTTCHECKING
static_assert(spaGameText[75] == "\x43\x6F\x6E\x65\x63\x74\x61\x6E\x64\x6F\x2E\x2E\x2E"); // NET_MESSAGE_CONNECT
static_assert(spaGameText[76] == "\x43\x72\x65\x61\x6E\x64\x6F\x20\x73\x61\x6C\x61\x2E\x2E\x2E"); // NET_MESSAGE_CREATE
static_assert(spaGameText[77] == "\x42\x75\x73\x63\x61\x6E\x64\x6F\x20\x72\x69\x76\x61\x6C\x2E\x2E\x2E"); // NET_MESSAGE_MATCHING
static_assert(spaGameText[78] == "\x43\x61\x6E\x63\x65\x6C\x61\x6E\x64\x6F\x2E\x2E\x2E"); // NET_MESSAGE_CANCEL
static_assert(spaGameText[79] == "\x53\x69\x6E\x63\x72\x6F\x6E\x69\x7A\x61\x6E\x64\x6F\x2E\x2E\x2E"); // NET_MESSAGE_SYNC
static_assert(spaGameText[80] == "\x43\x6F\x6D\x75\x6E\x69\x63\x61\x6E\x64\x6F\x2E\x2E\x2E"); // NET_MESSAGE_SERVERCONNECT
static_assert(spaGameText[81] == "\x53\x75\x62\x69\x65\x6E\x64\x6F\x20\x72\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x2E\x2E\x2E"); // NET_MESSAGE_REPLAYUPLOADING
static_assert(spaGameText[82] == "\x44\x65\x73\x63\x61\x72\x67\x61\x6E\x64\x6F\x20\x72\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x2E\x2E\x2E"); // NET_MESSAGE_REPLAYDOWNLOADING
static_assert(spaGameText[83] == "\x52\x69\x76\x61\x6C\x20\x65\x6E\x63\x6F\x6E\x74\x72\x61\x64\x6F\x2E"); // NET_MESSAGE_MATCHING_SUCCESS
static_assert(spaGameText[84] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x69\x6E\x69\x63\x69\x61\x6C\x69\x7A\x61\x72\x20\x6C\x61\x20\x72\x65\x64\x2E"); // NET_MESSAGE_ERROR_INIT
static_assert(spaGameText[85] == "\x53\x65\x20\x70\x65\x72\x64\x69\xF3\x20\x6C\x61\x20\x63\x6F\x6E\x65\x78\x69\xF3\x6E\x20\x63\x6F\x6E\x20\x65\x6C\x20\x73\x65\x72\x76\x69\x64\x6F\x72\x20\x64\x65\x20\x53\x74\x65\x61\x6D\x2E\x5C\x6E\x56\x6F\x6C\x76\x69\x65\x6E\x64\x6F\x20\x61\x6C\x20\x6D\x65\x6E\xFA\x20\x70\x72\x69\x6E\x63\x69\x70\x61\x6C\x2E"); // NET_MESSAGE_ERROR_DISCONNECT
static_assert(spaGameText[86] == "\x54\x75\x20\x63\x75\x65\x6E\x74\x61\x20\x74\x69\x65\x6E\x65\x20\x65\x6C\x20\x63\x6F\x6E\x74\x72\x6F\x6C\x20\x70\x61\x72\x65\x6E\x74\x61\x6C\x20\x61\x63\x74\x69\x76\x61\x64\x6F\x2C\x5C\x6E\x70\x6F\x72\x20\x6C\x6F\x20\x71\x75\x65\x20\x6E\x6F\x20\x70\x75\x65\x64\x65\x73\x20\x75\x73\x61\x72\x20\x6C\x6F\x73\x20\x73\x65\x72\x76\x69\x63\x69\x6F\x73\x20\x65\x6E\x20\x6C\xED\x6E\x65\x61\x2E"); // NET_MESSAGE_ERROR_RATING_AGE
static_assert(spaGameText[87] == "\x45\x72\x72\x6F\x72\x20\x61\x6C\x20\x63\x72\x65\x61\x72\x20\x6C\x61\x20\x73\x61\x6C\x61\x2E"); // NET_MESSAGE_ERROR_CREATE
static_assert(spaGameText[88] == "\x4E\x6F\x6D\x62\x72\x65\x20\x64\x65\x20\x73\x61\x6C\x61\x20\x6E\x6F\x20\x76\xE1\x6C\x69\x64\x6F\x2E"); // NET_MESSAGE_ERROR_SESSIONNAME
static_assert(spaGameText[89] == "\x45\x72\x72\x6F\x72\x20\x61\x6C\x20\x62\x75\x73\x63\x61\x72\x20\x72\x69\x76\x61\x6C\x2E"); // NET_MESSAGE_ERROR_MATCHING
static_assert(spaGameText[90] == "\x45\x72\x72\x6F\x72\x20\x61\x6C\x20\x62\x75\x73\x63\x61\x72\x20\x73\x61\x6C\x61\x73\x2E"); // NET_MESSAGE_ERROR_SEARCH
static_assert(spaGameText[91] == "\x4C\x61\x20\x6C\x61\x74\x65\x6E\x63\x69\x61\x20\x73\x75\x70\x65\x72\x61\x20\x65\x6C\x20\x6C\xED\x6D\x69\x74\x65\x20\x64\x65\x20\x6C\x61\x20\x73\x61\x6C\x61\x2E"); // NET_MESSAGE_ERROR_RTTFILTER
static_assert(spaGameText[92] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x63\x6F\x6E\x65\x63\x74\x61\x72\x20\x63\x6F\x6E\x20\x6C\x61\x20\x73\x61\x6C\x61\x2E"); // NET_MESSAGE_ERROR_CONNECT
static_assert(spaGameText[93] == "\x4C\x61\x20\x73\x61\x6C\x61\x20\x65\x73\x74\xE1\x20\x6C\x6C\x65\x6E\x61\x2E"); // NET_MESSAGE_ERROR_OVER
static_assert(spaGameText[94] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x63\x6F\x6E\x65\x63\x74\x61\x72\x2E\x20\x4C\x61\x73\x20\x76\x65\x72\x73\x69\x6F\x6E\x65\x73\x20\x6E\x6F\x20\x63\x6F\x69\x6E\x63\x69\x64\x65\x6E\x2E"); // NET_MESSAGE_ERROR_VERSION
static_assert(spaGameText[95] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x65\x64\x65\x20\x76\x65\x72\x20\x6C\x61\x20\x72\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x2E\x20\x4C\x61\x20\x76\x65\x72\x73\x69\xF3\x6E\x20\x6E\x6F\x20\x63\x6F\x69\x6E\x63\x69\x64\x65\x2E"); // NET_MESSAGE_ERROR_REPLAYVERSION
static_assert(spaGameText[96] == "\x53\x65\x20\x70\x65\x72\x64\x69\xF3\x20\x6C\x61\x20\x63\x6F\x6E\x65\x78\x69\xF3\x6E\x20\x6F\x20\x65\x6C\x20\x72\x69\x76\x61\x6C\x20\x6E\x6F\x20\x72\x65\x73\x70\x6F\x6E\x64\x65\x2E"); // NET_MESSAGE_ERROR_RANKMATCH_LOSTBATTELER
static_assert(spaGameText[97] == "\x53\x65\x20\x70\x65\x72\x64\x69\xF3\x20\x6C\x61\x20\x63\x6F\x6E\x65\x78\x69\xF3\x6E\x20\x63\x6F\x6E\x20\x65\x6C\x20\x72\x69\x76\x61\x6C\x2E"); // NET_MESSAGE_ERROR_RANKMATCH_LEAVEBATTELER
static_assert(spaGameText[98] == "\x53\x65\x20\x70\x65\x72\x64\x69\xF3\x20\x6C\x61\x20\x63\x6F\x6E\x65\x78\x69\xF3\x6E\x20\x6F\x20\x65\x6C\x20\x61\x6E\x66\x69\x74\x72\x69\xF3\x6E\x20\x6E\x6F\x20\x72\x65\x73\x70\x6F\x6E\x64\x65\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_HOSTLOST
static_assert(spaGameText[99] == "\x45\x6C\x20\x61\x6E\x66\x69\x74\x72\x69\xF3\x6E\x20\x74\x65\x20\x68\x61\x20\x65\x78\x70\x75\x6C\x73\x61\x64\x6F\x20\x64\x65\x20\x6C\x61\x20\x73\x61\x6C\x61\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_KICKED
static_assert(spaGameText[100] == "\x4C\x61\x20\x73\x61\x6C\x61\x20\x73\x65\x20\x68\x61\x20\x64\x69\x73\x75\x65\x6C\x74\x6F\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_BREAKUP
static_assert(spaGameText[101] == "\x53\x65\x20\x70\x65\x72\x64\x69\xF3\x20\x6C\x61\x20\x63\x6F\x6E\x65\x78\x69\xF3\x6E\x20\x63\x6F\x6E\x20\x65\x6C\x20\x72\x69\x76\x61\x6C\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_LEAVEBATTELER
static_assert(spaGameText[102] == "\x4C\x61\x20\x6C\x61\x74\x65\x6E\x63\x69\x61\x20\x69\x6E\x74\x65\x72\x72\x75\x6D\x70\x69\xF3\x20\x6C\x61\x20\x63\x6F\x6E\x65\x78\x69\xF3\x6E\x20\x63\x6F\x6E\x20\x65\x6C\x20\x61\x6E\x66\x69\x74\x72\x69\xF3\x6E\x2E\x5C\x6E\x46\x69\x6E\x20\x64\x65\x6C\x20\x6D\x6F\x64\x6F\x20\x65\x73\x70\x65\x63\x74\x61\x64\x6F\x72\x2E\x20\x56\x6F\x6C\x76\x69\x65\x6E\x64\x6F\x20\x61\x6C\x20\x6D\x65\x6E\xFA\x20\x65\x6E\x20\x6C\xED\x6E\x65\x61\x2E"); // NET_MESSAGE_ERROR_PLAYERMATCH_SPECTATE_OVER
static_assert(spaGameText[103] == "\x43\x61\x6D\x62\x69\xF3\x20\x65\x6C\x20\x65\x73\x74\x61\x64\x6F\x20\x64\x65\x20\x74\x75\x20\x73\x65\x73\x69\xF3\x6E\x2E\x5C\x6E\x56\x6F\x6C\x76\x69\x65\x6E\x64\x6F\x20\x61\x20\x6C\x61\x20\x70\x61\x6E\x74\x61\x6C\x6C\x61\x20\x64\x65\x20\x74\xED\x74\x75\x6C\x6F\x2E"); // NET_MESSAGE_ERROR_SIGNCHANGE
static_assert(spaGameText[104] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x63\x61\x72\x67\x61\x72\x20\x6C\x61\x20\x63\x6C\x61\x73\x69\x66\x69\x63\x61\x63\x69\xF3\x6E\x2E"); // NET_MESSAGE_ERROR_WEEKRANK
static_assert(spaGameText[105] == "\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\x6E\x6F\x20\x65\x73\x74\xE1\x20\x61\x63\x74\x69\x76\x61\x64\x6F\x2E"); // NET_MESSAGE_CLOUD_ERROR_00
static_assert(spaGameText[106] == "\x45\x73\x74\x65\x20\x6A\x75\x67\x61\x64\x6F\x72\x20\x6E\x6F\x20\x74\x69\x65\x6E\x65\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\x61\x63\x74\x69\x76\x61\x64\x6F\x2E"); // NET_MESSAGE_CLOUD_ERROR_01
static_assert(spaGameText[107] == "\x53\x69\x20\x63\x61\x6D\x62\x69\x61\x73\x20\x6C\x6F\x73\x20\x61\x6A\x75\x73\x74\x65\x73\x20\x64\x65\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\x64\x75\x72\x61\x6E\x74\x65\x20\x6C\x61\x20\x73\x65\x73\x69\xF3\x6E\x2C\x5C\x6E\x73\x61\x6C\x20\x79\x20\x76\x75\x65\x6C\x76\x65\x20\x61\x20\x65\x6E\x74\x72\x61\x72\x20\x65\x6E\x20\x65\x6C\x20\x6D\x6F\x64\x6F\x20\x65\x6E\x20\x6C\xED\x6E\x65\x61\x2E"); // NET_MESSAGE_CLOUD
static_assert(spaGameText[108] == "\x41\x63\x74\x69\x76\x61\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\x65\x6E\x20\x6C\x6F\x73\x20\x61\x6A\x75\x73\x74\x65\x73\x2E"); // NET_MESSAGE_RANK_CLOUD
static_assert(spaGameText[109] == "\x53\x65\x20\x72\x65\x63\x6F\x6D\x69\x65\x6E\x64\x61\x20\x61\x63\x74\x69\x76\x61\x72\x20\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\x65\x6E\x20\x6C\x6F\x73\x20\x61\x6A\x75\x73\x74\x65\x73\x2E"); // NET_MESSAGE_PLAYER_CLOUD
static_assert(spaGameText[110] == "\x53\x74\x65\x61\x6D\x20\x43\x6C\x6F\x75\x64\x20\x65\x73\x74\xE1\x20\x64\x65\x73\x61\x63\x74\x69\x76\x61\x64\x6F\x2E\x20\x4E\x6F\x20\x73\x65\x20\x72\x65\x67\x69\x73\x74\x72\xF3\x20\x65\x6C\x20\x72\x65\x73\x75\x6C\x74\x61\x64\x6F\x2E"); // NET_MESSAGE_RESULT_CLOUD
static_assert(spaGameText[111] == "\x4E\x6F\x20\x73\x65\x20\x65\x6E\x63\x6F\x6E\x74\x72\xF3\x20\x74\x75\x20\x70\x65\x72\x66\x69\x6C\x2E\x20\xBF\x43\x72\x65\x61\x72\x20\x75\x6E\x6F\x20\x6E\x75\x65\x76\x6F\x3F"); // NET_MESSAGE_ASK_INFO_CREATE
static_assert(spaGameText[112] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x6F\x62\x74\x65\x6E\x65\x72\x20\x65\x6C\x20\x70\x65\x72\x66\x69\x6C\x20\x64\x65\x20\x6A\x75\x67\x61\x64\x6F\x72\x2E\x20\xBF\x52\x65\x69\x6E\x74\x65\x6E\x74\x61\x72\x3F"); // NET_MESSAGE_ASK_INFO_RETRY
static_assert(spaGameText[113] == "\x43\x72\x65\x61\x72\x20\x75\x6E\x20\x70\x65\x72\x66\x69\x6C\x20\x6E\x75\x65\x76\x6F\x20\x72\x65\x69\x6E\x69\x63\x69\x61\x72\xE1\x20\x74\x75\x73\x20\x64\x61\x74\x6F\x73\x2E\x20\xBF\x43\x6F\x6E\x74\x69\x6E\x75\x61\x72\x3F"); // NET_MESSAGE_ASK_INFO_RECREATE
static_assert(spaGameText[114] == "\x53\x65\x20\x65\x6E\x63\x6F\x6E\x74\x72\xF3\x20\x74\x75\x20\x70\x65\x72\x66\x69\x6C\x20\x65\x6E\x20\x65\x6C\x20\x73\x65\x72\x76\x69\x64\x6F\x72\x2E\x20\xBF\x52\x65\x73\x74\x61\x75\x72\x61\x72\x6C\x6F\x3F"); // NET_MESSAGE_ASK_INFO_RESTORE
static_assert(spaGameText[115] == "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x6C\x20\x6D\x65\x6E\xFA\x20\x70\x72\x69\x6E\x63\x69\x70\x61\x6C\x3F"); // NET_MESSAGE_ASK_INFO_RETURN
static_assert(spaGameText[116] == "\xBF\x47\x75\x61\x72\x64\x61\x72\x20\x65\x73\x74\x61\x20\x72\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x3F"); // NET_MESSAGE_ASK_REPLAYSAVE
static_assert(spaGameText[117] == "\xBF\x44\x65\x73\x63\x61\x72\x67\x61\x72\x20\x6C\x61\x20\x72\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x20\x64\x65\x20\x65\x73\x74\x65\x20\x6A\x75\x67\x61\x64\x6F\x72\x3F"); // NET_MESSAGE_ASK_REPLAYDOWNLOAD
static_assert(spaGameText[118] == "\xBF\x53\x61\x6C\x69\x72\x20\x64\x65\x20\x6C\x61\x20\x73\x61\x6C\x61\x3F"); // NET_MESSAGE_ASK_OUTROOM
static_assert(spaGameText[119] == "\xBF\x44\x69\x73\x6F\x6C\x76\x65\x72\x20\x65\x73\x74\x61\x20\x73\x61\x6C\x61\x3F"); // NET_MESSAGE_ASK_OUTROOMFORHOST
static_assert(spaGameText[120] == "\xBF\x45\x78\x70\x75\x6C\x73\x61\x72\x20\x61\x20\x65\x73\x74\x65\x20\x6D\x69\x65\x6D\x62\x72\x6F\x20\x64\x65\x20\x6C\x61\x20\x73\x61\x6C\x61\x3F"); // NET_MESSAGE_ASK_KICK
static_assert(spaGameText[121] == "\xBF\x45\x6E\x74\x72\x65\x6E\x61\x72\x20\x6D\x69\x65\x6E\x74\x72\x61\x73\x20\x65\x73\x70\x65\x72\x61\x73\x20\x72\x69\x76\x61\x6C\x3F"); // NET_MESSAGE_ASK_TRAININGWAIT
static_assert(spaGameText[122] == "\x53\x65\x20\x68\x61\x20\x75\x6E\x69\x64\x6F\x20\x75\x6E\x20\x6A\x75\x67\x61\x64\x6F\x72\x2E\x20\x56\x75\x65\x6C\x76\x65\x20\x61\x20\x6C\x61\x20\x73\x61\x6C\x61\x2E"); // NET_MESSAGE_PLAYERCOMING
static_assert(spaGameText[123] == "\x4E\x6F\x20\x73\x65\x20\x65\x6E\x63\x6F\x6E\x74\x72\x61\x72\x6F\x6E\x20\x73\x61\x6C\x61\x73\x2E"); // NET_MESSAGE_ROOMZERO
static_assert(spaGameText[124] == "\x53\x65\x20\x69\x6E\x74\x65\x72\x72\x75\x6D\x70\x69\x72\xE1\x20\x6C\x61\x20\x70\x61\x72\x74\x69\x64\x61\x20\x70\x61\x72\x61\x20\x61\x63\x65\x70\x74\x61\x72\x20\x6C\x61\x20\x69\x6E\x76\x69\x74\x61\x63\x69\xF3\x6E\x2E\x5C\x6E\x4E\x6F\x20\x73\x65\x20\x67\x75\x61\x72\x64\x61\x72\xE1\x20\x74\x75\x20\x70\x72\x6F\x67\x72\x65\x73\x6F\x2E"); // NET_MESSAGE_INVITE
static_assert(spaGameText[125] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x65\x64\x65\x20\x61\x63\x65\x70\x74\x61\x72\x20\x6C\x61\x20\x69\x6E\x76\x69\x74\x61\x63\x69\xF3\x6E\x20\x64\x75\x72\x61\x6E\x74\x65\x20\x65\x73\x74\x61\x20\x6F\x70\x65\x72\x61\x63\x69\xF3\x6E\x2E"); // NET_MESSAGE_INVITE_ERROR
static_assert(spaGameText[126] == "\x59\x61\x20\x65\x73\x74\xE1\x73\x20\x65\x6E\x20\x75\x6E\x61\x20\x73\x65\x73\x69\xF3\x6E\x2E\x20\x4E\x6F\x20\x70\x75\x65\x64\x65\x73\x20\x61\x63\x65\x70\x74\x61\x72\x20\x6C\x61\x20\x69\x6E\x76\x69\x74\x61\x63\x69\xF3\x6E\x2E"); // NET_MESSAGE_INVITE_SESSIONDOING
static_assert(spaGameText[127] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x61\x63\x74\x75\x61\x6C\x69\x7A\x61\x72\x20\x65\x6C\x20\x70\x65\x72\x66\x69\x6C\x20\x64\x65\x20\x6A\x75\x67\x61\x64\x6F\x72\x2E"); // NET_MESSAGE_ERROR_INFOUPDATE
static_assert(spaGameText[128] == "\xBF\x52\x65\x69\x6E\x74\x65\x6E\x74\x61\x72\x3F"); // NET_MESSAGE_SCOREUP_ASK_RETRY
static_assert(spaGameText[129] == "\xBF\x53\x75\x62\x69\x72\x20\x74\x75\x20\x70\x75\x6E\x74\x75\x61\x63\x69\xF3\x6E\x3F\x5C\x6E\x28\x53\x6F\x6C\x6F\x20\x65\x6E\x74\x72\x61\x72\xE1\x20\x65\x6E\x20\x6C\x61\x20\x63\x6C\x61\x73\x69\x66\x69\x63\x61\x63\x69\xF3\x6E\x20\x73\x69\x20\x73\x75\x70\x65\x72\x61\x73\x20\x74\x75\x20\x72\xE9\x63\x6F\x72\x64\x2E\x29"); // NET_MESSAGE_SCOREUP_UPLOAD
static_assert(spaGameText[130] == "\x53\x75\x62\x69\x65\x6E\x64\x6F\x20\x70\x75\x6E\x74\x75\x61\x63\x69\xF3\x6E\x2E\x2E\x2E"); // NET_MESSAGE_SCOREUP_SERVER_ACCESS
static_assert(spaGameText[131] == "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x73\x75\x62\x69\x72\x20\x6C\x61\x20\x70\x75\x6E\x74\x75\x61\x63\x69\xF3\x6E\x2E"); // NET_MESSAGE_SCOREUP_ERROR_UPLOAD
static_assert(spaGameText[132] == "\x43\x61\x72\x67\x61\x6E\x64\x6F\x2E\x2E\x2E"); // NET_MESSAGE_RANKING_GET
static_assert(spaGameText[133] == "\x43\x6F\x6D\x70\x72\x6F\x62\x61\x6E\x64\x6F\x20\x6C\x61\x20\x63\x6F\x6E\x65\x78\x69\xF3\x6E\x20\x63\x6F\x6E\x20\x65\x6C\x20\x72\x69\x76\x61\x6C\x2E\x20\x45\x73\x70\x65\x72\x61"); // NET_MESSAGE_CONNECT_CHECK
struct TextRow { std::string_view value[7]; };
inline constexpr TextRow strings[] = {
    {{"\x25\x73\x0A\x0A\x91\xB1\x8D\x73\x82\xB5\x82\xDC\x82\xB7\x82\xA9\x81\x48", "\x25\x73\x0A\x0A\x43\x6F\x6E\x74\x69\x6E\x75\x65\x3F", "\x25\x73\x0A\x0A\xCA\xC7\xB7\xF1\xBC\xCC\xD0\xF8\xA3\xBF", "\x25\x73\x0A\x0A\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F", "\x25\x73\x0A\x0A\xCF\xF0\xEE\xE4\xEE\xEB\xE6\xE8\xF2\xFC\x3F", "\x25\x73\x0A\x0A\x43\x6F\x6E\x74\x69\x6E\x75\x65\x72\x20\x3F", "\x25\x73\x0A\x0A\xBF\x43\x6F\x6E\x74\x69\x6E\x75\x61\x72\x3F"}},
    {{"\x83\x47\x83\x89\x81\x5B", "\x45\x72\x72\x6F\x72", "\xB4\xED\xCE\xF3", "\xBF\xC0\xB7\xF9", "\xCE\xF8\xE8\xE1\xEA\xE0", "\x45\x72\x72\x65\x75\x72", "\x45\x72\x72\x6F\x72"}},
    {{"\x83\x7D\x83\x62\x83\x60\x83\x93\x83\x4F\x92\x86", "\x4D\x61\x74\x63\x68\x69\x6E\x67", "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4", "\xB8\xC5\xC4\xAA\x20\xC1\xDF", "\xCF\xEE\xE4\xE1\xEE\xF0\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xE0", "\x52\x65\x63\x68\x65\x72\x63\x68\x65", "\x42\x75\x73\x63\x61\x6E\x64\x6F\x20\x72\x69\x76\x61\x6C"}},
    {{"\x83\x7D\x83\x62\x83\x60\x83\x93\x83\x4F\x92\x86\x81\x45", "\x4D\x61\x74\x63\x68\x69\x6E\x67\x2E", "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4\x2E", "\xB8\xC5\xC4\xAA\x20\xC1\xDF\x2E", "\xCF\xEE\xE4\xE1\xEE\xF0\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xE0\x2E", "\x52\x65\x63\x68\x65\x72\x63\x68\x65\x2E", "\x42\x75\x73\x63\x61\x6E\x64\x6F\x20\x72\x69\x76\x61\x6C\x2E"}},
    {{"\x83\x7D\x83\x62\x83\x60\x83\x93\x83\x4F\x92\x86\x81\x45\x81\x45", "\x4D\x61\x74\x63\x68\x69\x6E\x67\x2E\x2E", "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4\x2E\x2E", "\xB8\xC5\xC4\xAA\x20\xC1\xDF\x2E\x2E", "\xCF\xEE\xE4\xE1\xEE\xF0\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xE0\x2E\x2E", "\x52\x65\x63\x68\x65\x72\x63\x68\x65\x2E\x2E", "\x42\x75\x73\x63\x61\x6E\x64\x6F\x20\x72\x69\x76\x61\x6C\x2E\x2E"}},
    {{"\x83\x7D\x83\x62\x83\x60\x83\x93\x83\x4F\x92\x86\x81\x45\x81\x45\x81\x45", "\x4D\x61\x74\x63\x68\x69\x6E\x67\x2E\x2E\x2E", "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4\x2E\x2E\x2E", "\xB8\xC5\xC4\xAA\x20\xC1\xDF\x2E\x2E\x2E", "\xCF\xEE\xE4\xE1\xEE\xF0\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xE0\x2E\x2E\x2E", "\x52\x65\x63\x68\x65\x72\x63\x68\x65\x2E\x2E\x2E", "\x42\x75\x73\x63\x61\x6E\x64\x6F\x20\x72\x69\x76\x61\x6C\x2E\x2E\x2E"}},
    {{"\x91\x8A\x8E\xE8\x82\xC6\x82\xCC\x92\xCA\x90\x4D\x8F\xF3\x91\xD4\x82\xF0\x8A\x6D\x94\x46\x82\xB5\x82\xC4\x82\xA2\x82\xDC\x82\xB7\x81\x42\x82\xB5\x82\xCE\x82\xE7\x82\xAD\x82\xA8\x91\xD2\x82\xBF\x82\xAD\x82\xBE\x82\xB3\x82\xA2", "\x43\x68\x65\x63\x6B\x69\x6E\x67\x20\x63\x6F\x6E\x6E\x65\x63\x74\x69\x6F\x6E\x20\x77\x69\x74\x68\x20\x6F\x70\x70\x6F\x6E\x65\x6E\x74\x2E\x20\x50\x6C\x65\x61\x73\x65\x20\x77\x61\x69\x74", "\xD5\xFD\xD4\xDA\xC8\xB7\xC8\xCF\xD3\xEB\xB6\xD4\xCA\xD6\xB5\xC4\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2", "\xBB\xF3\xB4\xEB\xBF\xCD\xC0\xC7\x20\xC5\xEB\xBD\xC5\x20\xBB\xF3\xC5\xC2\xB8\xA6\x20\xC8\xAE\xC0\xCE\xC7\xCF\xB0\xED\x20\xC0\xD6\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xC0\xE1\xBD\xC3\xB8\xB8\x20\xB1\xE2\xB4\xD9\xB7\xC1\x20\xC1\xD6\xBC\xBC\xBF\xE4", "\xCF\xF0\xEE\xE2\xE5\xF0\xEA\xE0\x20\xF1\xE2\xFF\xE7\xE8\x20\xF1\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xEE\xEC\x2E\x20\xCF\xEE\xE6\xE0\xEB\xF3\xE9\xF1\xF2\xE0\x2C\x20\xEF\xEE\xE4\xEE\xE6\xE4\xE8\xF2\xE5", "\x54\x65\x73\x74\x20\x64\x65\x20\x63\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x61\x76\x65\x63\x20\x6C\x27\x61\x64\x76\x65\x72\x73\x61\x69\x72\x65\x2E\x20\x50\x61\x74\x69\x65\x6E\x74\x65\x7A", "\x43\x6F\x6D\x70\x72\x6F\x62\x61\x6E\x64\x6F\x20\x6C\x61\x20\x63\x6F\x6E\x65\x78\x69\xF3\x6E\x20\x63\x6F\x6E\x20\x65\x6C\x20\x72\x69\x76\x61\x6C\x2E\x20\x45\x73\x70\x65\x72\x61"}},
    {{"\x91\x8A\x8E\xE8\x82\xC6\x82\xCC\x92\xCA\x90\x4D\x8F\xF3\x91\xD4\x82\xF0\x8A\x6D\x94\x46\x82\xB5\x82\xC4\x82\xA2\x82\xDC\x82\xB7\x81\x42\x82\xB5\x82\xCE\x82\xE7\x82\xAD\x82\xA8\x91\xD2\x82\xBF\x82\xAD\x82\xBE\x82\xB3\x82\xA2\x81\x45", "\x43\x68\x65\x63\x6B\x69\x6E\x67\x20\x63\x6F\x6E\x6E\x65\x63\x74\x69\x6F\x6E\x20\x77\x69\x74\x68\x20\x6F\x70\x70\x6F\x6E\x65\x6E\x74\x2E\x20\x50\x6C\x65\x61\x73\x65\x20\x77\x61\x69\x74\x2E", "\xD5\xFD\xD4\xDA\xC8\xB7\xC8\xCF\xD3\xEB\xB6\xD4\xCA\xD6\xB5\xC4\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2\x2E", "\xBB\xF3\xB4\xEB\xBF\xCD\xC0\xC7\x20\xC5\xEB\xBD\xC5\x20\xBB\xF3\xC5\xC2\xB8\xA6\x20\xC8\xAE\xC0\xCE\xC7\xCF\xB0\xED\x20\xC0\xD6\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xC0\xE1\xBD\xC3\xB8\xB8\x20\xB1\xE2\xB4\xD9\xB7\xC1\x20\xC1\xD6\xBC\xBC\xBF\xE4\x2E", "\xCF\xF0\xEE\xE2\xE5\xF0\xEA\xE0\x20\xF1\xE2\xFF\xE7\xE8\x20\xF1\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xEE\xEC\x2E\x20\xCF\xEE\xE6\xE0\xEB\xF3\xE9\xF1\xF2\xE0\x2C\x20\xEF\xEE\xE4\xEE\xE6\xE4\xE8\xF2\xE5\x2E", "\x54\x65\x73\x74\x20\x64\x65\x20\x63\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x61\x76\x65\x63\x20\x6C\x27\x61\x64\x76\x65\x72\x73\x61\x69\x72\x65\x2E\x20\x50\x61\x74\x69\x65\x6E\x74\x65\x7A\x2E", "\x43\x6F\x6D\x70\x72\x6F\x62\x61\x6E\x64\x6F\x20\x6C\x61\x20\x63\x6F\x6E\x65\x78\x69\xF3\x6E\x20\x63\x6F\x6E\x20\x65\x6C\x20\x72\x69\x76\x61\x6C\x2E\x20\x45\x73\x70\x65\x72\x61\x2E"}},
    {{"\x91\x8A\x8E\xE8\x82\xC6\x82\xCC\x92\xCA\x90\x4D\x8F\xF3\x91\xD4\x82\xF0\x8A\x6D\x94\x46\x82\xB5\x82\xC4\x82\xA2\x82\xDC\x82\xB7\x81\x42\x82\xB5\x82\xCE\x82\xE7\x82\xAD\x82\xA8\x91\xD2\x82\xBF\x82\xAD\x82\xBE\x82\xB3\x82\xA2\x81\x45\x81\x45", "\x43\x68\x65\x63\x6B\x69\x6E\x67\x20\x63\x6F\x6E\x6E\x65\x63\x74\x69\x6F\x6E\x20\x77\x69\x74\x68\x20\x6F\x70\x70\x6F\x6E\x65\x6E\x74\x2E\x20\x50\x6C\x65\x61\x73\x65\x20\x77\x61\x69\x74\x2E\x2E", "\xD5\xFD\xD4\xDA\xC8\xB7\xC8\xCF\xD3\xEB\xB6\xD4\xCA\xD6\xB5\xC4\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2\x2E\x2E", "\xBB\xF3\xB4\xEB\xBF\xCD\xC0\xC7\x20\xC5\xEB\xBD\xC5\x20\xBB\xF3\xC5\xC2\xB8\xA6\x20\xC8\xAE\xC0\xCE\xC7\xCF\xB0\xED\x20\xC0\xD6\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xC0\xE1\xBD\xC3\xB8\xB8\x20\xB1\xE2\xB4\xD9\xB7\xC1\x20\xC1\xD6\xBC\xBC\xBF\xE4\x2E\x2E", "\xCF\xF0\xEE\xE2\xE5\xF0\xEA\xE0\x20\xF1\xE2\xFF\xE7\xE8\x20\xF1\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xEE\xEC\x2E\x20\xCF\xEE\xE6\xE0\xEB\xF3\xE9\xF1\xF2\xE0\x2C\x20\xEF\xEE\xE4\xEE\xE6\xE4\xE8\xF2\xE5\x2E\x2E", "\x54\x65\x73\x74\x20\x64\x65\x20\x63\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x61\x76\x65\x63\x20\x6C\x27\x61\x64\x76\x65\x72\x73\x61\x69\x72\x65\x2E\x20\x50\x61\x74\x69\x65\x6E\x74\x65\x7A\x2E\x2E", "\x43\x6F\x6D\x70\x72\x6F\x62\x61\x6E\x64\x6F\x20\x6C\x61\x20\x63\x6F\x6E\x65\x78\x69\xF3\x6E\x20\x63\x6F\x6E\x20\x65\x6C\x20\x72\x69\x76\x61\x6C\x2E\x20\x45\x73\x70\x65\x72\x61\x2E\x2E"}},
    {{"\x91\x8A\x8E\xE8\x82\xC6\x82\xCC\x92\xCA\x90\x4D\x8F\xF3\x91\xD4\x82\xF0\x8A\x6D\x94\x46\x82\xB5\x82\xC4\x82\xA2\x82\xDC\x82\xB7\x81\x42\x82\xB5\x82\xCE\x82\xE7\x82\xAD\x82\xA8\x91\xD2\x82\xBF\x82\xAD\x82\xBE\x82\xB3\x82\xA2\x81\x45\x81\x45\x81\x45", "\x43\x68\x65\x63\x6B\x69\x6E\x67\x20\x63\x6F\x6E\x6E\x65\x63\x74\x69\x6F\x6E\x20\x77\x69\x74\x68\x20\x6F\x70\x70\x6F\x6E\x65\x6E\x74\x2E\x20\x50\x6C\x65\x61\x73\x65\x20\x77\x61\x69\x74\x2E\x2E\x2E", "\xD5\xFD\xD4\xDA\xC8\xB7\xC8\xCF\xD3\xEB\xB6\xD4\xCA\xD6\xB5\xC4\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2\x2E\x2E\x2E", "\xBB\xF3\xB4\xEB\xBF\xCD\xC0\xC7\x20\xC5\xEB\xBD\xC5\x20\xBB\xF3\xC5\xC2\xB8\xA6\x20\xC8\xAE\xC0\xCE\xC7\xCF\xB0\xED\x20\xC0\xD6\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xC0\xE1\xBD\xC3\xB8\xB8\x20\xB1\xE2\xB4\xD9\xB7\xC1\x20\xC1\xD6\xBC\xBC\xBF\xE4\x2E\x2E\x2E", "\xCF\xF0\xEE\xE2\xE5\xF0\xEA\xE0\x20\xF1\xE2\xFF\xE7\xE8\x20\xF1\x20\xF1\xEE\xEF\xE5\xF0\xED\xE8\xEA\xEE\xEC\x2E\x20\xCF\xEE\xE6\xE0\xEB\xF3\xE9\xF1\xF2\xE0\x2C\x20\xEF\xEE\xE4\xEE\xE6\xE4\xE8\xF2\xE5\x2E\x2E\x2E", "\x54\x65\x73\x74\x20\x64\x65\x20\x63\x6F\x6E\x6E\x65\x78\x69\x6F\x6E\x20\x61\x76\x65\x63\x20\x6C\x27\x61\x64\x76\x65\x72\x73\x61\x69\x72\x65\x2E\x20\x50\x61\x74\x69\x65\x6E\x74\x65\x7A\x2E\x2E\x2E", "\x43\x6F\x6D\x70\x72\x6F\x62\x61\x6E\x64\x6F\x20\x6C\x61\x20\x63\x6F\x6E\x65\x78\x69\xF3\x6E\x20\x63\x6F\x6E\x20\x65\x6C\x20\x72\x69\x76\x61\x6C\x2E\x20\x45\x73\x70\x65\x72\x61\x2E\x2E\x2E"}},
    {{"\x83\x51\x81\x5B\x83\x80\x82\xF0\x8F\x49\x97\xB9\x82\xB5\x82\xDC\x82\xB7\x81\x41\x82\xE6\x82\xEB\x82\xB5\x82\xA2\x82\xC5\x82\xB7\x82\xA9\x81\x48", "\x51\x75\x69\x74\x20\x74\x68\x65\x20\x67\x61\x6D\x65\x3F", "\xC8\xB7\xB6\xA8\xD2\xAA\xCD\xCB\xB3\xF6\xD3\xCE\xCF\xB7\xC2\xF0\xA3\xBF", "\xB0\xD4\xC0\xD3\xC0\xBB\x20\xC1\xBE\xB7\xE1\xC7\xD5\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F", "\xC2\xFB\xE9\xF2\xE8\x20\xE8\xE7\x20\xE8\xE3\xF0\xFB\x3F", "\x51\x75\x69\x74\x74\x65\x72\x20\x6C\x65\x20\x6A\x65\x75\x20\x3F", "\xBF\x53\x61\x6C\x69\x72\x20\x64\x65\x6C\x20\x6A\x75\x65\x67\x6F\x3F"}},
    {{"\x83\x5E\x83\x43\x83\x67\x83\x8B\x89\xE6\x96\xCA\x82\xD6\x96\xDF\x82\xE8\x82\xDC\x82\xB7\x81\x41\x82\xE6\x82\xEB\x82\xB5\x82\xA2\x82\xC5\x82\xB7\x82\xA9\x81\x48", "\x52\x65\x74\x75\x72\x6E\x20\x74\x6F\x20\x74\x68\x65\x20\x74\x69\x74\x6C\x65\x20\x73\x63\x72\x65\x65\x6E\x3F", "\xC8\xB7\xB6\xA8\xD2\xAA\xB7\xB5\xBB\xD8\xB1\xEA\xCC\xE2\xBB\xAD\xC3\xE6\xC2\xF0\xA3\xBF", "\xC5\xB8\xC0\xCC\xC6\xB2\x20\xC8\xAD\xB8\xE9\xC0\xB8\xB7\xCE\x20\xB5\xB9\xBE\xC6\xB0\xA9\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F", "\xC2\xE5\xF0\xED\xF3\xF2\xFC\xF1\xFF\x20\xED\xE0\x20\xF2\xE8\xF2\xF3\xEB\xFC\xED\xFB\xE9\x20\xFD\xEA\xF0\xE0\xED\x3F", "\x52\x65\x76\x65\x6E\x69\x72\x20\xE0\x20\x6C\x27\xE9\x63\x72\x61\x6E\x20\x74\x69\x74\x72\x65\x20\x3F", "\xBF\x56\x6F\x6C\x76\x65\x72\x20\x61\x20\x6C\x61\x20\x70\x61\x6E\x74\x61\x6C\x6C\x61\x20\x64\x65\x20\x74\xED\x74\x75\x6C\x6F\x3F"}},
    {{"\x56\x2D\x53\x79\x6E\x63\x95\xCF\x8D\x58\x82\xCC\x94\xBD\x89\x66\x82\xCC\x82\xBD\x82\xDF\x82\xC9\x83\x51\x81\x5B\x83\x80\x82\xF0\x8D\xC4\x8B\x4E\x93\xAE\x82\xB5\x82\xC4\x82\xE6\x82\xEB\x82\xB5\x82\xA2\x82\xC5\x82\xB7\x82\xA9\x81\x48", "\x52\x65\x73\x74\x61\x72\x74\x20\x74\x68\x65\x20\x67\x61\x6D\x65\x20\x74\x6F\x20\x61\x70\x70\x6C\x79\x20\x74\x68\x65\x20\x56\x2D\x53\x79\x6E\x63\x20\x63\x68\x61\x6E\x67\x65\x3F", "\xCE\xAA\xCA\xB9\xB4\xB9\xD6\xB1\xCD\xAC\xB2\xBD\xC9\xE8\xD6\xC3\xC9\xFA\xD0\xA7\xA3\xAC\xCA\xC7\xB7\xF1\xD6\xD8\xC6\xF4\xD3\xCE\xCF\xB7\xA3\xBF", "\xBC\xF6\xC1\xF7\x20\xB5\xBF\xB1\xE2\xC8\xAD\x20\xBA\xAF\xB0\xE6\xC0\xBB\x20\xC0\xFB\xBF\xEB\xC7\xCF\xB1\xE2\x20\xC0\xA7\xC7\xD8\x20\xB0\xD4\xC0\xD3\xC0\xBB\x20\xC0\xE7\xBD\xC3\xC0\xDB\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F", "\xCF\xE5\xF0\xE5\xE7\xE0\xEF\xF3\xF1\xF2\xE8\xF2\xFC\x20\xE8\xE3\xF0\xF3\x20\xE4\xEB\xFF\x20\xEF\xF0\xE8\xEC\xE5\xED\xE5\xED\xE8\xFF\x20\xED\xE0\xF1\xF2\xF0\xEE\xE5\xEA\x20\x56\x2D\x53\x79\x6E\x63\x3F", "\x52\x65\x6C\x61\x6E\x63\x65\x72\x20\x6C\x65\x20\x6A\x65\x75\x20\x70\x6F\x75\x72\x20\x61\x70\x70\x6C\x69\x71\x75\x65\x72\x20\x6C\x65\x20\x72\xE9\x67\x6C\x61\x67\x65\x20\x64\x65\x20\x73\x79\x6E\x63\x68\x72\x6F\x6E\x69\x73\x61\x74\x69\x6F\x6E\x20\x76\x65\x72\x74\x69\x63\x61\x6C\x65\x20\x3F", "\xBF\x52\x65\x69\x6E\x69\x63\x69\x61\x72\x20\x65\x6C\x20\x6A\x75\x65\x67\x6F\x20\x70\x61\x72\x61\x20\x61\x70\x6C\x69\x63\x61\x72\x20\x65\x6C\x20\x61\x6A\x75\x73\x74\x65\x20\x64\x65\x20\x56\x2D\x53\x79\x6E\x63\x3F"}},
    {{"\x83\x51\x81\x5B\x83\x80\x82\xF0\x8F\x49\x97\xB9\x82\xB5\x82\xDC\x82\xB7\x81\x41\x82\xE6\x82\xEB\x82\xB5\x82\xA2\x82\xC5\x82\xB7\x82\xA9\x81\x48", "\x51\x75\x69\x74\x20\x74\x68\x65\x20\x67\x61\x6D\x65\x3F", "\xC8\xB7\xB6\xA8\xD2\xAA\xCD\xCB\xB3\xF6\xD3\xCE\xCF\xB7\xC2\xF0\xA3\xBF", "\xB0\xD4\xC0\xD3\xC0\xBB\x20\xC1\xBE\xB7\xE1\xC7\xD5\xB4\xCF\xB4\xD9\x2E\x20\xB0\xE8\xBC\xD3\xC7\xCF\xBD\xC3\xB0\xDA\xBD\xC0\xB4\xCF\xB1\xEE\x3F", "\xC2\xFB\xE9\xF2\xE8\x20\xE8\xE7\x20\xE8\xE3\xF0\xFB\x3F", "\x51\x75\x69\x74\x74\x65\x72\x20\x6C\x65\x20\x6A\x65\x75\x20\x3F", "\xBF\x53\x61\x6C\x69\x72\x20\x64\x65\x6C\x20\x6A\x75\x65\x67\x6F\x3F"}},
    {{"\x20\x81\x75\x83\x74\x83\x48\x83\x8B\x83\x5F\x82\xAA\x91\xB6\x8D\xDD\x82\xB5\x82\xDC\x82\xB9\x82\xF1\x81\x76", "\x20\x5B\x46\x6F\x6C\x64\x65\x72\x20\x6E\x6F\x74\x20\x66\x6F\x75\x6E\x64\x5D", "\x20\xA1\xB8\xCE\xC4\xBC\xFE\xBC\xD0\xB2\xBB\xB4\xE6\xD4\xDA\xA1\xB9", "\x20\xA1\xB8\xC6\xFA\xB4\xF5\xB0\xA1\x20\xC1\xB8\xC0\xE7\xC7\xCF\xC1\xF6\x20\xBE\xCA\xBD\xC0\xB4\xCF\xB4\xD9\xA1\xB9", "\x20\x5B\xCF\xE0\xEF\xEA\xE0\x20\xED\xE5\x20\xED\xE0\xE9\xE4\xE5\xED\xE0\x5D", "\x20\x5B\x44\x6F\x73\x73\x69\x65\x72\x20\x69\x6E\x74\x72\x6F\x75\x76\x61\x62\x6C\x65\x5D", "\x20\x5B\x43\x61\x72\x70\x65\x74\x61\x20\x6E\x6F\x20\x65\x6E\x63\x6F\x6E\x74\x72\x61\x64\x61\x5D"}},
    {{"\x20\x81\x75\x83\x8A\x83\x76\x83\x8C\x83\x43\x83\x74\x83\x40\x83\x43\x83\x8B\x82\xAA\x91\xB6\x8D\xDD\x82\xB5\x82\xDC\x82\xB9\x82\xF1\x81\x76", "\x20\x5B\x52\x65\x70\x6C\x61\x79\x20\x66\x69\x6C\x65\x20\x6E\x6F\x74\x20\x66\x6F\x75\x6E\x64\x5D", "\x20\xA1\xB8\xC2\xBC\xCF\xF1\xCE\xC4\xBC\xFE\xB2\xBB\xB4\xE6\xD4\xDA\xA1\xB9", "\x20\xA1\xB8\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xC6\xC4\xC0\xCF\xC0\xCC\x20\xC1\xB8\xC0\xE7\xC7\xCF\xC1\xF6\x20\xBE\xCA\xBD\xC0\xB4\xCF\xB4\xD9\xA1\xB9", "\x20\x5B\xD4\xE0\xE9\xEB\x20\xEF\xEE\xE2\xF2\xEE\xF0\xE0\x20\xED\xE5\x20\xED\xE0\xE9\xE4\xE5\xED\x5D", "\x20\x5B\x52\x65\x70\x6C\x61\x79\x20\x69\x6E\x74\x72\x6F\x75\x76\x61\x62\x6C\x65\x5D", "\x20\x5B\x41\x72\x63\x68\x69\x76\x6F\x20\x64\x65\x20\x72\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x20\x6E\x6F\x20\x65\x6E\x63\x6F\x6E\x74\x72\x61\x64\x6F\x5D"}},
    {{"\x83\x56\x83\x49\x83\x93", "\x53\x69\x6F\x6E", "\xD7\xCF\xD4\xB7", "\xBD\xC3\xBF\xC2", "\xD1\xE8\xEE\xED", "\x53\x69\x6F\x6E", "\x53\x69\x6F\x6E"}},
    {{"\x83\x41\x83\x8B\x83\x4E\x83\x46\x83\x43\x83\x68", "\x41\x72\x63\x75\x65\x69\x64", "\xB0\xAE\xB6\xFB\xBF\xFC\xCC\xD8", "\xBE\xCB\xC4\xF9\xC0\xCC\xB5\xE5", "\xC0\xF0\xEA\xE2\xE5\xE9\xE4", "\x41\x72\x63\x75\x65\x69\x64", "\x41\x72\x63\x75\x65\x69\x64"}},
    {{"\x83\x56\x83\x47\x83\x8B", "\x43\x69\x65\x6C", "\xCF\xA3\xD2\xAE\xB6\xFB", "\xBD\xC3\xBF\xA4", "\xD1\xE8\xFD\xEB\xFC", "\x43\x69\x65\x6C", "\x43\x69\x65\x6C"}},
    {{"\x89\x93\x96\xEC\x8F\x48\x97\x74", "\x54\x6F\x68\x6E\x6F\x20\x41\x6B\x69\x68\x61", "\xD4\xB6\xD2\xB0\xC7\xEF\xD2\xB6", "\xC5\xE4\xBF\xC0\xB3\xEB\x20\xBE\xC6\xC5\xB0\xC7\xCF", "\xD2\xEE\xED\xEE\x20\xC0\xEA\xE8\xF5\xE0", "\x54\x6F\x68\x6E\x6F\x20\x41\x6B\x69\x68\x61", "\x54\x6F\x68\x6E\x6F\x20\x41\x6B\x69\x68\x61"}},
    {{"\xE3\xC5\x90\x89", "\x48\x69\x73\x75\x69", "\xF4\xE4\xB4\xE4", "\xC8\xF7\xBD\xBA\xC0\xCC", "\xD5\xE8\xF1\xF3\xE8", "\x48\x69\x73\x75\x69", "\x48\x69\x73\x75\x69"}},
    {{"\xE0\xE6\xE0\xDF", "\x4B\x6F\x68\x61\x6B\x75", "\xE7\xFA\xE7\xEA", "\xC4\xDA\xC7\xCF\xC4\xED", "\xCA\xEE\xF5\xE0\xEA\xF3", "\x4B\x6F\x68\x61\x6B\x75", "\x4B\x6F\x68\x61\x6B\x75"}},
    {{"\xE3\xC5\x90\x89\x81\x95\xE0\xE6\xE0\xDF", "\x48\x69\x73\x75\x69\x20\x26\x20\x4B\x6F\x68\x61\x6B\x75", "\xF4\xE4\xB4\xE4\xA3\xA6\xE7\xFA\xE7\xEA", "\xC8\xF7\xBD\xBA\xC0\xCC\x20\x26\x20\xC4\xDA\xC7\xCF\xC4\xED", "\xD5\xE8\xF1\xF3\xE8\x20\xE8\x20\xCA\xEE\xF5\xE0\xEA\xF3", "\x48\x69\x73\x75\x69\x20\x65\x74\x20\x4B\x6F\x68\x61\x6B\x75", "\x48\x69\x73\x75\x69\x20\x79\x20\x4B\x6F\x68\x61\x6B\x75"}},
    {{"\x89\x93\x96\xEC\x8E\x75\x8B\x4D", "\x54\x6F\x68\x6E\x6F\x20\x53\x68\x69\x6B\x69", "\xD4\xB6\xD2\xB0\xD6\xBE\xB9\xF3", "\xC5\xE4\xBF\xC0\xB3\xEB\x20\xBD\xC3\xC5\xB0", "\xD2\xEE\xED\xEE\x20\xD1\xE8\xEA\xE8", "\x54\x6F\x68\x6E\x6F\x20\x53\x68\x69\x6B\x69", "\x54\x6F\x68\x6E\x6F\x20\x53\x68\x69\x6B\x69"}},
    {{"\x97\x4C\x8A\xD4\x93\x73\x8C\xC3", "\x41\x72\x69\x6D\x61\x20\x4D\x69\x79\x61\x6B\x6F", "\xD3\xD0\xBC\xE4\xB6\xBC\xB9\xC5", "\xBE\xC6\xB8\xAE\xB8\xB6\x20\xB9\xCC\xBE\xDF\xC4\xDA", "\xC0\xF0\xE8\xEC\xE0\x20\xCC\xE8\xFF\xEA\xEE", "\x41\x72\x69\x6D\x61\x20\x4D\x69\x79\x61\x6B\x6F", "\x41\x72\x69\x6D\x61\x20\x4D\x69\x79\x61\x6B\x6F"}},
    {{"\x83\x8F\x83\x89\x83\x4C\x83\x41\x82\xCC\x96\xE9", "\x57\x61\x6C\x6C\x61\x63\x68\x69\x61", "\xCD\xDF\xC0\xAD\xC6\xEB\xD1\xC7\xD6\xAE\xD2\xB9", "\xBF\xD0\xB6\xF3\xC5\xB0\xBE\xC6\xC0\xC7\x20\xB9\xE3", "\xCD\xEE\xF7\xFC\x20\xC2\xE0\xEB\xE0\xF5\xE8\xE8", "\x4E\x75\x69\x74\x20\x64\x65\x20\x56\x61\x6C\x61\x63\x68\x69\x65", "\x4E\x6F\x63\x68\x65\x20\x64\x65\x20\x56\x61\x6C\x61\x71\x75\x69\x61"}},
    {{"\x83\x6C\x83\x8D\x81\x45\x83\x4A\x83\x49\x83\x58", "\x4E\x72\x76\x6E\x71\x73\x72\x20\x43\x68\x61\x6F\x73", "\xC4\xE1\xC2\xBB\xA1\xA4\xBF\xA8\xB0\xC2\xCB\xB9", "\xB3\xD7\xB7\xCE\x20\xC4\xAB\xBF\xC0\xBD\xBA", "\xCD\xE5\xF0\xEE\x20\xD5\xE0\xEE\xF1", "\x4E\x72\x76\x6E\x71\x73\x72\x20\x43\x68\x61\x6F\x73", "\x4E\x72\x76\x6E\x71\x73\x72\x20\x43\x68\x61\x6F\x73"}},
    {{"\x8B\x7A\x8C\x8C\x8B\x53\x83\x56\x83\x49\x83\x93", "\x53\x69\x6F\x6E\x20\x54\x41\x54\x41\x52\x49", "\xCE\xFC\xD1\xAA\xB9\xED\xD7\xCF\xD4\xB7", "\xC8\xED\xC7\xF7\xB1\xCD\x20\xBD\xC3\xBF\xC2", "\xC2\xE0\xEC\xEF\xE8\xF0\x20\xD1\xE8\xEE\xED", "\x53\x69\x6F\x6E\x20\x76\x61\x6D\x70\x69\x72\x65", "\x53\x69\x6F\x6E\x20\x76\x61\x6D\x70\x69\x72\x61"}},
    {{"\x96\x5C\x91\x96\x83\x41\x83\x8B\x83\x4E\x83\x46\x83\x43\x83\x68", "\x52\x65\x64\x20\x41\x72\x63\x75\x65\x69\x64", "\xB1\xA9\xD7\xDF\xB0\xAE\xB6\xFB\xBF\xFC\xCC\xD8", "\xC6\xF8\xC1\xD6\x20\xBE\xCB\xC4\xF9\xC0\xCC\xB5\xE5", "\xCA\xF0\xE0\xF1\xED\xE0\xFF\x20\xC0\xF0\xEA\xE2\xE5\xE9\xE4", "\x41\x72\x63\x75\x65\x69\x64\x20\x72\x6F\x75\x67\x65", "\x41\x72\x63\x75\x65\x69\x64\x20\x72\x6F\x6A\x61"}},
    {{"\x90\xD4\x8E\xE5\x8F\x48\x97\x74", "\x41\x6B\x69\x68\x61\x20\x56\x65\x72\x6D\x69\x6C\x69\x6F\x6E", "\xB3\xE0\xD6\xF7\xC7\xEF\xD2\xB6", "\xC0\xFB\xC1\xD6\x20\xBE\xC6\xC5\xB0\xC7\xCF", "\xC0\xEB\xE0\xFF\x20\xC0\xEA\xE8\xF5\xE0", "\x41\x6B\x69\x68\x61\x20\x76\x65\x72\x6D\x69\x6C\x6C\x6F\x6E", "\x41\x6B\x69\x68\x61\x20\x62\x65\x72\x6D\x65\x6C\x6C\xF3\x6E"}},
    {{"\x83\x81\x83\x4A\x83\x71\x83\x58\x83\x43", "\x4D\x65\x63\x68\x2D\x48\x69\x73\x75\x69", "\xBB\xFA\xD0\xB5\xF4\xE4\xB4\xE4", "\xB8\xDE\xC4\xAB\xC8\xF7\xBD\xBA\xC0\xCC", "\xCC\xE5\xF5\xE0\x2D\xD5\xE8\xF1\xF3\xE8", "\x4D\x65\x63\x68\x2D\x48\x69\x73\x75\x69", "\x4D\x65\x63\x68\x2D\x48\x69\x73\x75\x69"}},
    {{"\x8E\xB5\x96\xE9\x8E\x75\x8B\x4D", "\x4E\x61\x6E\x61\x79\x61\x20\x53\x68\x69\x6B\x69", "\xC6\xDF\xD2\xB9\xD6\xBE\xB9\xF3", "\xB3\xAA\xB3\xAA\xBE\xDF\x20\xBD\xC3\xC5\xB0", "\xCD\xE0\xED\xE0\xFF\x20\xD1\xE8\xEA\xE8", "\x4E\x61\x6E\x61\x79\x61\x20\x53\x68\x69\x6B\x69", "\x4E\x61\x6E\x61\x79\x61\x20\x53\x68\x69\x6B\x69"}},
    {{"\x8B\x7C\x92\xCB\x82\xB3\x82\xC2\x82\xAB", "\x59\x75\x6D\x69\x7A\x75\x6B\x61\x20\x53\x61\x74\x73\x75\x6B\x69", "\xB9\xAD\xDA\xA3\xCE\xE5\xD4\xC2", "\xC0\xAF\xB9\xCC\xC1\xEE\xC4\xAB\x20\xBB\xE7\xC3\xF7\xC5\xB0", "\xDE\xEC\xE8\xE4\xE7\xF3\xEA\xE0\x20\xD1\xE0\xF6\xF3\xEA\xE8", "\x59\x75\x6D\x69\x7A\x75\x6B\x61\x20\x53\x61\x74\x73\x75\x6B\x69", "\x59\x75\x6D\x69\x7A\x75\x6B\x61\x20\x53\x61\x74\x73\x75\x6B\x69"}},
    {{"\x83\x8C\x83\x93", "\x4C\x65\x6E", "\xC1\xAB", "\xB7\xBB", "\xCB\xE5\xED", "\x4C\x65\x6E", "\x4C\x65\x6E"}},
    {{"\x8A\xAE\x91\x53\x95\x90\x91\x95\x83\x56\x83\x47\x83\x8B", "\x50\x6F\x77\x65\x72\x65\x64\x20\x43\x69\x65\x6C", "\xCD\xEA\xC8\xAB\xCE\xE4\xD7\xB0\xCF\xA3\xD2\xAE\xB6\xFB", "\xBF\xCF\xC0\xFC\xB9\xAB\xC0\xE5\x20\xBD\xC3\xBF\xA4", "\xC2\xEE\xEE\xF0\xF3\xE6\xB8\xED\xED\xE0\xFF\x20\xD1\xE8\xFD\xEB\xFC", "\x43\x69\x65\x6C\x20\x65\x6E\x20\x61\x72\x6D\x65\x73", "\x43\x69\x65\x6C\x20\x61\x72\x6D\x61\x64\x61"}},
    {{"\x83\x6C\x83\x52\x83\x41\x83\x8B\x83\x4E", "\x4E\x65\x63\x6F\x2D\x41\x72\x63", "\xC3\xA8\xBC\xA7", "\xB3\xD7\xC4\xDA\xBE\xCB\xC5\xA9", "\xCD\xE5\xEA\xEE\x2D\xC0\xF0\xEA", "\x4E\x65\x63\x6F\x2D\x41\x72\x63", "\x4E\x65\x63\x6F\x2D\x41\x72\x63"}},
    {{"\x91\x93\x8D\xE8\x90\xC2\x8E\x71", "\x41\x6F\x7A\x61\x6B\x69\x20\x41\x6F\x6B\x6F", "\xB2\xD4\xC6\xE9\xC7\xE0\xD7\xD3", "\xBE\xC6\xBF\xC0\xC0\xDA\xC5\xB0\x20\xBE\xC6\xBF\xC0\xC4\xDA", "\xC0\xEE\xE4\xE7\xE0\xEA\xE8\x20\xC0\xEE\xEA\xEE", "\x41\x6F\x7A\x61\x6B\x69\x20\x41\x6F\x6B\x6F", "\x41\x6F\x7A\x61\x6B\x69\x20\x41\x6F\x6B\x6F"}},
    {{"\x94\x92\x83\x8C\x83\x93", "\x57\x68\x69\x74\x65\x20\x4C\x65\x6E", "\xB0\xD7\xC1\xAB", "\xC8\xAD\xC0\xCC\xC6\xAE\x20\xB7\xBB", "\xC1\xE5\xEB\xE0\xFF\x20\xCB\xE5\xED", "\x4C\x65\x6E\x20\x62\x6C\x61\x6E\x63\x68\x65", "\x4C\x65\x6E\x20\x62\x6C\x61\x6E\x63\x61"}},
    {{"\x83\x6C\x83\x52\x83\x41\x83\x8B\x83\x4E\x81\x45\x83\x4A\x83\x49\x83\x58", "\x4E\x65\x63\x6F\x2D\x41\x72\x63\x20\x43\x68\x61\x6F\x73", "\xBB\xEC\xE3\xE7\xC3\xA8\xBC\xA7", "\xB3\xD7\xC4\xDA\xBE\xCB\xC5\xA9\x20\xC4\xAB\xBF\xC0\xBD\xBA", "\xCD\xE5\xEA\xEE\x2D\xC0\xF0\xEA\x20\xD5\xE0\xEE\xF1", "\x4E\x65\x63\x6F\x2D\x41\x72\x63\x20\x43\x68\x61\x6F\x73", "\x4E\x65\x63\x6F\x2D\x41\x72\x63\x20\x43\x68\x61\x6F\x73"}},
    {{"\xE7\x61\x8A\xD4\x8D\x67\x96\x80", "\x4B\x69\x73\x68\x69\x6D\x61\x20\x4B\x6F\x75\x6D\x61", "\xD4\xFE\xBC\xE4\xBA\xEC\xC4\xA6", "\xC5\xB0\xBD\xC3\xB8\xB6\x20\xC4\xDA\xBF\xEC\xB8\xB6", "\xCA\xE8\xF1\xE8\xEC\xE0\x20\xCA\xEE\xF3\xEC\xE0", "\x4B\x69\x73\x68\x69\x6D\x61\x20\x4B\x6F\x75\x6D\x61", "\x4B\x69\x73\x68\x69\x6D\x61\x20\x4B\x6F\x75\x6D\x61"}},
    {{"\x89\x93\x96\xEC\x8F\x48\x97\x74\x81\x69\x90\xA7\x95\x9E\x81\x6A", "\x54\x6F\x68\x6E\x6F\x20\x41\x6B\x69\x68\x61\x20\x28\x55\x6E\x69\x66\x6F\x72\x6D\x29", "\xD4\xB6\xD2\xB0\xC7\xEF\xD2\xB6\xA3\xA8\xD6\xC6\xB7\xFE\xA3\xA9", "\xC5\xE4\xBF\xC0\xB3\xEB\x20\xBE\xC6\xC5\xB0\xC7\xCF\x28\xB1\xB3\xBA\xB9\x29", "\xD2\xEE\xED\xEE\x20\xC0\xEA\xE8\xF5\xE0\x20\x28\xF4\xEE\xF0\xEC\xE0\x29", "\x54\x6F\x68\x6E\x6F\x20\x41\x6B\x69\x68\x61\x20\x28\x75\x6E\x69\x66\x6F\x72\x6D\x65\x29", "\x54\x6F\x68\x6E\x6F\x20\x41\x6B\x69\x68\x61\x20\x28\x75\x6E\x69\x66\x6F\x72\x6D\x65\x29"}},
    {{"\x83\x8A\x81\x5B\x83\x59\x83\x6F\x83\x43\x83\x74\x83\x46", "\x52\x69\x65\x73\x62\x79\x66\x65", "\xC0\xF2\xD7\xC8\xB0\xDD\xEC\xB3", "\xB8\xAE\xC1\xEE\xB9\xD9\xC0\xCC\xC6\xE4", "\xD0\xE8\xE7\xE1\xE0\xE9\xF4\xE5", "\x52\x69\x65\x73\x62\x79\x66\x65", "\x52\x69\x65\x73\x62\x79\x66\x65"}},
    {{"\x83\x8D\x83\x41", "\x52\x6F\x61", "\xC2\xDE\xD1\xC7", "\xB7\xCE\xBE\xC6", "\xD0\xEE\xE0", "\x52\x6F\x61", "\x52\x6F\x61"}},
    {{"\x83\x6C\x83\x52\x81\x95\x83\x81\x83\x4A\x83\x71\x83\x58\x83\x43", "\x4E\x65\x63\x6F\x20\x26\x20\x4D\x65\x63\x68\x2D\x48\x69\x73\x75\x69", "\xC3\xA8\xBC\xA7\xA3\xA6\xBB\xFA\xD0\xB5\xF4\xE4\xB4\xE4", "\xB3\xD7\xC4\xDA\x20\x26\x20\xB8\xDE\xC4\xAB\xC8\xF7\xBD\xBA\xC0\xCC", "\xCD\xE5\xEA\xEE\x20\xE8\x20\xCC\xE5\xF5\xE0\x2D\xD5\xE8\xF1\xF3\xE8", "\x4E\x65\x63\x6F\x20\x65\x74\x20\x4D\x65\x63\x68\x2D\x48\x69\x73\x75\x69", "\x4E\x65\x63\x6F\x20\x79\x20\x4D\x65\x63\x68\x2D\x48\x69\x73\x75\x69"}},
    {{"\xE0\xE6\xE0\xDF\x81\x95\x83\x81\x83\x4A\x83\x71\x83\x58\x83\x43", "\x4B\x6F\x68\x61\x6B\x75\x20\x26\x20\x4D\x65\x63\x68\x2D\x48\x69\x73\x75\x69", "\xE7\xFA\xE7\xEA\xA3\xA6\xBB\xFA\xD0\xB5\xF4\xE4\xB4\xE4", "\xC4\xDA\xC7\xCF\xC4\xED\x20\x26\x20\xB8\xDE\xC4\xAB\xC8\xF7\xBD\xBA\xC0\xCC", "\xCA\xEE\xF5\xE0\xEA\xF3\x20\xE8\x20\xCC\xE5\xF5\xE0\x2D\xD5\xE8\xF1\xF3\xE8", "\x4B\x6F\x68\x61\x6B\x75\x20\x65\x74\x20\x4D\x65\x63\x68\x2D\x48\x69\x73\x75\x69", "\x4B\x6F\x68\x61\x6B\x75\x20\x79\x20\x4D\x65\x63\x68\x2D\x48\x69\x73\x75\x69"}},
    {{"\x97\xBC\x8B\x56\x8E\xAE", "\x52\x79\x6F\x75\x67\x69\x20\x53\x68\x69\x6B\x69", "\xC1\xBD\xD2\xC7\xCA\xBD", "\xB7\xE1\xBF\xEC\xB1\xE2\x20\xBD\xC3\xC5\xB0", "\xD0\xB8\xE3\xE8\x20\xD1\xE8\xEA\xE8", "\x52\x79\x6F\x75\x67\x69\x20\x53\x68\x69\x6B\x69", "\x52\x79\x6F\x75\x67\x69\x20\x53\x68\x69\x6B\x69"}},
    {{"\x90\x5E\x91\x63\x83\x41\x83\x8B\x83\x4E\x83\x46\x83\x43\x83\x68", "\x41\x72\x63\x68\x65\x74\x79\x70\x65\x3A\x20\x45\x61\x72\x74\x68", "\xD5\xE6\xD7\xE6\xB0\xAE\xB6\xFB\xBF\xFC\xCC\xD8", "\xBE\xC6\xC5\xB0\xC5\xB8\xC0\xD4\x3A\x20\xBE\xEE\xBD\xBA", "\xC0\xF0\xF5\xE5\xF2\xE8\xEF\x3A\x20\xC7\xE5\xEC\xEB\xFF", "\x41\x72\x63\x68\xE9\x74\x79\x70\x65\x20\x3A\x20\x54\x65\x72\x72\x65", "\x41\x72\x71\x75\x65\x74\x69\x70\x6F\x3A\x20\x54\x69\x65\x72\x72\x61"}},
    {{"\x95\x73\x96\xBE\x82\xC8\x83\x4C\x83\x83\x83\x89\x83\x4E\x83\x5E\x81\x5B", "\x55\x6E\x6B\x6E\x6F\x77\x6E\x20\x63\x68\x61\x72\x61\x63\x74\x65\x72", "\xCE\xB4\xD6\xAA\xBD\xC7\xC9\xAB", "\xBE\xCB\x20\xBC\xF6\x20\xBE\xF8\xB4\xC2\x20\xC4\xB3\xB8\xAF\xC5\xCD", "\xCD\xE5\xE8\xE7\xE2\xE5\xF1\xF2\xED\xFB\xE9\x20\xEF\xE5\xF0\xF1\xEE\xED\xE0\xE6", "\x50\x65\x72\x73\x6F\x6E\x6E\x61\x67\x65\x20\x69\x6E\x63\x6F\x6E\x6E\x75", "\x50\x65\x72\x73\x6F\x6E\x61\x6A\x65\x20\x64\x65\x73\x63\x6F\x6E\x6F\x63\x69\x64\x6F"}},
    {{"\x95\x73\x96\xBE\x82\xC8\x83\x4C\x83\x83\x83\x89\x83\x4E\x83\x5E\x81\x5B", "\x55\x6E\x6B\x6E\x6F\x77\x6E\x20\x63\x68\x61\x72\x61\x63\x74\x65\x72", "\xCE\xB4\xD6\xAA\xBD\xC7\xC9\xAB", "\xBE\xCB\x20\xBC\xF6\x20\xBE\xF8\xB4\xC2\x20\xC4\xB3\xB8\xAF\xC5\xCD", "\xCD\xE5\xE8\xE7\xE2\xE5\xF1\xF2\xED\xFB\xE9\x20\xEF\xE5\xF0\xF1\xEE\xED\xE0\xE6", "\x50\x65\x72\x73\x6F\x6E\x6E\x61\x67\x65\x20\x69\x6E\x63\x6F\x6E\x6E\x75", "\x50\x65\x72\x73\x6F\x6E\x61\x6A\x65\x20\x64\x65\x73\x63\x6F\x6E\x6F\x63\x69\x64\x6F"}},
    {{"\x83\x8A\x83\x76\x83\x8C\x83\x43\x83\x74\x83\x40\x83\x43\x83\x8B\x82\xCC\x83\x6F\x81\x5B\x83\x57\x83\x87\x83\x93\x82\xAA\x88\xE1\x82\xA2\x82\xDC\x82\xB7", "\x49\x6E\x63\x6F\x6D\x70\x61\x74\x69\x62\x6C\x65\x20\x72\x65\x70\x6C\x61\x79\x20\x76\x65\x72\x73\x69\x6F\x6E", "\xC2\xBC\xCF\xF1\xCE\xC4\xBC\xFE\xB0\xE6\xB1\xBE\xB2\xBB\xC6\xA5\xC5\xE4", "\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xC6\xC4\xC0\xCF\xC0\xC7\x20\xB9\xF6\xC0\xFC\xC0\xCC\x20\xB4\xD9\xB8\xA8\xB4\xCF\xB4\xD9", "\xCD\xE5\xF1\xEE\xE2\xEC\xE5\xF1\xF2\xE8\xEC\xE0\xFF\x20\xE2\xE5\xF0\xF1\xE8\xFF\x20\xF4\xE0\xE9\xEB\xE0\x20\xEF\xEE\xE2\xF2\xEE\xF0\xE0", "\x56\x65\x72\x73\x69\x6F\x6E\x20\x64\x75\x20\x72\x65\x70\x6C\x61\x79\x20\x69\x6E\x63\x6F\x6D\x70\x61\x74\x69\x62\x6C\x65", "\x56\x65\x72\x73\x69\xF3\x6E\x20\x64\x65\x20\x72\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x20\x69\x6E\x63\x6F\x6D\x70\x61\x74\x69\x62\x6C\x65"}},
    {{"\x90\x65\x83\x74\x83\x48\x83\x8B\x83\x5F\x82\xAA\x91\xB6\x8D\xDD\x82\xB5\x82\xDC\x82\xB9\x82\xF1\x81\x41\x88\xEA\x93\x78\x83\x74\x83\x40\x83\x43\x83\x8B\x83\x81\x83\x6A\x83\x85\x81\x5B\x82\xF0\x8F\x49\x97\xB9\x82\xB3\x82\xB9\x82\xC4\x82\xAD\x82\xBE\x82\xB3\x82\xA2", "\x50\x61\x72\x65\x6E\x74\x20\x66\x6F\x6C\x64\x65\x72\x20\x6E\x6F\x74\x20\x66\x6F\x75\x6E\x64\x2E\x20\x43\x6C\x6F\x73\x65\x20\x74\x68\x65\x20\x66\x69\x6C\x65\x20\x6D\x65\x6E\x75\x20\x66\x69\x72\x73\x74\x2E", "\xC9\xCF\xBC\xB6\xCE\xC4\xBC\xFE\xBC\xD0\xB2\xBB\xB4\xE6\xD4\xDA\xA3\xAC\xC7\xEB\xCF\xC8\xB9\xD8\xB1\xD5\xCE\xC4\xBC\xFE\xB2\xCB\xB5\xA5", "\xBB\xF3\xC0\xA7\x20\xC6\xFA\xB4\xF5\xB0\xA1\x20\xC1\xB8\xC0\xE7\xC7\xCF\xC1\xF6\x20\xBE\xCA\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xC6\xC4\xC0\xCF\x20\xB8\xDE\xB4\xBA\xB8\xA6\x20\xC7\xD1\x20\xB9\xF8\x20\xB4\xDD\xBE\xC6\x20\xC1\xD6\xBC\xBC\xBF\xE4", "\xD0\xEE\xE4\xE8\xF2\xE5\xEB\xFC\xF1\xEA\xE0\xFF\x20\xEF\xE0\xEF\xEA\xE0\x20\xED\xE5\x20\xED\xE0\xE9\xE4\xE5\xED\xE0\x2E\x20\xC7\xE0\xEA\xF0\xEE\xE9\xF2\xE5\x20\xEC\xE5\xED\xFE\x20\xF4\xE0\xE9\xEB\xEE\xE2\x2E", "\x44\x6F\x73\x73\x69\x65\x72\x20\x70\x61\x72\x65\x6E\x74\x20\x69\x6E\x74\x72\x6F\x75\x76\x61\x62\x6C\x65\x2E\x20\x46\x65\x72\x6D\x65\x7A\x20\x64\x27\x61\x62\x6F\x72\x64\x20\x6C\x65\x20\x6D\x65\x6E\x75\x20\x64\x65\x73\x20\x66\x69\x63\x68\x69\x65\x72\x73\x2E", "\x4E\x6F\x20\x73\x65\x20\x65\x6E\x63\x6F\x6E\x74\x72\xF3\x20\x6C\x61\x20\x63\x61\x72\x70\x65\x74\x61\x20\x73\x75\x70\x65\x72\x69\x6F\x72\x2E\x20\x43\x69\x65\x72\x72\x61\x20\x65\x6C\x20\x6D\x65\x6E\xFA\x20\x64\x65\x20\x61\x72\x63\x68\x69\x76\x6F\x73\x2E"}},
    {{"\x83\x74\x83\x48\x83\x8B\x83\x5F\x82\xAA\x91\xB6\x8D\xDD\x82\xB5\x82\xDC\x82\xB9\x82\xF1", "\x46\x6F\x6C\x64\x65\x72\x20\x6E\x6F\x74\x20\x66\x6F\x75\x6E\x64", "\xCE\xC4\xBC\xFE\xBC\xD0\xB2\xBB\xB4\xE6\xD4\xDA", "\xC6\xFA\xB4\xF5\xB0\xA1\x20\xC1\xB8\xC0\xE7\xC7\xCF\xC1\xF6\x20\xBE\xCA\xBD\xC0\xB4\xCF\xB4\xD9", "\xCF\xE0\xEF\xEA\xE0\x20\xED\xE5\x20\xED\xE0\xE9\xE4\xE5\xED\xE0", "\x44\x6F\x73\x73\x69\x65\x72\x20\x69\x6E\x74\x72\x6F\x75\x76\x61\x62\x6C\x65", "\x43\x61\x72\x70\x65\x74\x61\x20\x6E\x6F\x20\x65\x6E\x63\x6F\x6E\x74\x72\x61\x64\x61"}},
    {{"\x83\x74\x83\x40\x83\x43\x83\x8B\x82\xAA\x91\xB6\x8D\xDD\x82\xB5\x82\xC8\x82\xA2\x82\xA9\x81\x41\x95\x73\x96\xBE\x82\xC8\x83\x74\x83\x40\x83\x43\x83\x8B\x82\xC5\x82\xB7", "\x4D\x69\x73\x73\x69\x6E\x67\x20\x6F\x72\x20\x75\x6E\x72\x65\x63\x6F\x67\x6E\x69\x7A\x65\x64\x20\x66\x69\x6C\x65", "\xCE\xC4\xBC\xFE\xB2\xBB\xB4\xE6\xD4\xDA\xBB\xF2\xCE\xAA\xCE\xB4\xD6\xAA\xCE\xC4\xBC\xFE", "\xC6\xC4\xC0\xCF\xC0\xCC\x20\xC1\xB8\xC0\xE7\xC7\xCF\xC1\xF6\x20\xBE\xCA\xB0\xC5\xB3\xAA\x20\xBE\xCB\x20\xBC\xF6\x20\xBE\xF8\xB4\xC2\x20\xC6\xC4\xC0\xCF\xC0\xD4\xB4\xCF\xB4\xD9", "\xD4\xE0\xE9\xEB\x20\xED\xE5\x20\xED\xE0\xE9\xE4\xE5\xED\x20\xE8\xEB\xE8\x20\xE8\xEC\xE5\xE5\xF2\x20\xED\xE5\xE8\xE7\xE2\xE5\xF1\xF2\xED\xFB\xE9\x20\xF4\xEE\xF0\xEC\xE0\xF2", "\x46\x69\x63\x68\x69\x65\x72\x20\x61\x62\x73\x65\x6E\x74\x20\x6F\x75\x20\x6E\x6F\x6E\x20\x72\x65\x63\x6F\x6E\x6E\x75", "\x41\x72\x63\x68\x69\x76\x6F\x20\x69\x6E\x65\x78\x69\x73\x74\x65\x6E\x74\x65\x20\x6F\x20\x64\x65\x73\x63\x6F\x6E\x6F\x63\x69\x64\x6F"}},
    {{"\x88\xEA\x82\xC2\x8F\xE3\x82\xCC\x83\x74\x83\x48\x83\x8B\x83\x5F\x82\xD6", "\x47\x6F\x20\x75\x70\x20\x6F\x6E\x65\x20\x66\x6F\x6C\x64\x65\x72", "\xB7\xB5\xBB\xD8\xC9\xCF\xD2\xBB\xBC\xB6\xCE\xC4\xBC\xFE\xBC\xD0", "\xBB\xF3\xC0\xA7\x20\xC6\xFA\xB4\xF5\xB7\xCE", "\xCD\xE0\x20\xF3\xF0\xEE\xE2\xE5\xED\xFC\x20\xE2\xE2\xE5\xF0\xF5", "\x52\x65\x6D\x6F\x6E\x74\x65\x72\x20\x61\x75\x20\x64\x6F\x73\x73\x69\x65\x72\x20\x70\x61\x72\x65\x6E\x74", "\x53\x75\x62\x69\x72\x20\x75\x6E\x20\x6E\x69\x76\x65\x6C"}},
    {{"\x83\x8A\x83\x76\x83\x8C\x83\x43\x83\x74\x83\x40\x83\x43\x83\x8B\x82\xCC\x83\x54\x83\x43\x83\x59\x82\xAA\x91\xE5\x82\xAB\x82\xB7\x82\xAC\x82\xE9", "\x52\x65\x70\x6C\x61\x79\x20\x66\x69\x6C\x65\x20\x74\x6F\x6F\x20\x6C\x61\x72\x67\x65", "\xC2\xBC\xCF\xF1\xCE\xC4\xBC\xFE\xCC\xE5\xBB\xFD\xB9\xFD\xB4\xF3", "\xB8\xAE\xC7\xC3\xB7\xB9\xC0\xCC\x20\xC6\xC4\xC0\xCF\x20\xC5\xA9\xB1\xE2\xB0\xA1\x20\xB3\xCA\xB9\xAB\x20\xC5\xAE\xB4\xCF\xB4\xD9", "\xD4\xE0\xE9\xEB\x20\xEF\xEE\xE2\xF2\xEE\xF0\xE0\x20\xF1\xEB\xE8\xF8\xEA\xEE\xEC\x20\xE2\xE5\xEB\xE8\xEA", "\x46\x69\x63\x68\x69\x65\x72\x20\x64\x65\x20\x72\x65\x70\x6C\x61\x79\x20\x74\x72\x6F\x70\x20\x76\x6F\x6C\x75\x6D\x69\x6E\x65\x75\x78", "\x45\x6C\x20\x61\x72\x63\x68\x69\x76\x6F\x20\x64\x65\x20\x72\x65\x70\x65\x74\x69\x63\x69\xF3\x6E\x20\x65\x73\x20\x64\x65\x6D\x61\x73\x69\x61\x64\x6F\x20\x67\x72\x61\x6E\x64\x65"}},
    {{"\x20\x8B\x4E\x93\xAE\x83\x81\x83\x6A\x83\x85\x81\x5B", "\x20\x53\x74\x61\x72\x74\x75\x70\x20\x4D\x65\x6E\x75", "\x20\xC6\xF4\xB6\xAF\xB2\xCB\xB5\xA5", "\x20\xBD\xC3\xC0\xDB\x20\xB8\xDE\xB4\xBA", "\x20\xCC\xE5\xED\xFE\x20\xE7\xE0\xEF\xF3\xF1\xEA\xE0", "\x20\x4D\x65\x6E\x75\x20\x64\x65\x20\x64\xE9\x6D\x61\x72\x72\x61\x67\x65", "\x20\x4D\x65\x6E\xFA\x20\x64\x65\x20\x69\x6E\x69\x63\x69\x6F"}},
    {{"\x42\x47\x83\x66\x81\x5B\x83\x5E\x82\xAA\x90\xB3\x8F\xED\x82\xC9\x93\x57\x8A\x4A\x82\xC5\x82\xAB\x82\xDC\x82\xB9\x82\xF1\x81\x41\x83\x66\x81\x5B\x83\x5E\x82\xCC\x83\x6F\x81\x5B\x83\x57\x83\x87\x83\x93\x82\xAA\x8C\xC3\x82\xA2\x89\xC2\x94\x5C\x90\xAB\x82\xAA\x82\xA0\x82\xE8\x82\xDC\x82\xB7", "\x43\x6F\x75\x6C\x64\x20\x6E\x6F\x74\x20\x75\x6E\x70\x61\x63\x6B\x20\x62\x61\x63\x6B\x67\x72\x6F\x75\x6E\x64\x20\x64\x61\x74\x61\x2E\x20\x49\x74\x20\x6D\x61\x79\x20\x62\x65\x20\x6F\x75\x74\x20\x6F\x66\x20\x64\x61\x74\x65\x2E", "\xCE\xDE\xB7\xA8\xD5\xFD\xB3\xA3\xD5\xB9\xBF\xAA\xB1\xB3\xBE\xB0\xCA\xFD\xBE\xDD\xA3\xAC\xCA\xFD\xBE\xDD\xB0\xE6\xB1\xBE\xBF\xC9\xC4\xDC\xB9\xFD\xBE\xC9", "\xB9\xE8\xB0\xE6\x20\xB5\xA5\xC0\xCC\xC5\xCD\xB8\xA6\x20\xC1\xA4\xBB\xF3\xC0\xFB\xC0\xB8\xB7\xCE\x20\xC7\xAE\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9\x2E\x20\xB5\xA5\xC0\xCC\xC5\xCD\x20\xB9\xF6\xC0\xFC\xC0\xCC\x20\xBF\xC0\xB7\xA1\xB5\xC7\xBE\xFA\xC0\xBB\x20\xBC\xF6\x20\xC0\xD6\xBD\xC0\xB4\xCF\xB4\xD9", "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xF0\xE0\xF1\xEF\xE0\xEA\xEE\xE2\xE0\xF2\xFC\x20\xE4\xE0\xED\xED\xFB\xE5\x20\xF4\xEE\xED\xE0\x2E\x20\xC2\xEE\xE7\xEC\xEE\xE6\xED\xEE\x2C\x20\xE2\xE5\xF0\xF1\xE8\xFF\x20\xF3\xF1\xF2\xE0\xF0\xE5\xEB\xE0\x2E", "\x49\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x20\x64\x65\x20\x64\xE9\x63\x6F\x6D\x70\x72\x65\x73\x73\x65\x72\x20\x6C\x65\x73\x20\x64\x6F\x6E\x6E\xE9\x65\x73\x20\x64\x75\x20\x64\xE9\x63\x6F\x72\x2E\x20\x45\x6C\x6C\x65\x73\x20\x73\x6F\x6E\x74\x20\x70\x65\x75\x74\x2D\xEA\x74\x72\x65\x20\x6F\x62\x73\x6F\x6C\xE8\x74\x65\x73\x2E", "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x69\x65\x72\x6F\x6E\x20\x65\x78\x74\x72\x61\x65\x72\x20\x6C\x6F\x73\x20\x66\x6F\x6E\x64\x6F\x73\x2E\x20\x4C\x6F\x73\x20\x64\x61\x74\x6F\x73\x20\x70\x6F\x64\x72\xED\x61\x6E\x20\x65\x73\x74\x61\x72\x20\x64\x65\x73\x61\x63\x74\x75\x61\x6C\x69\x7A\x61\x64\x6F\x73\x2E"}},
    {{"\x44\x69\x72\x65\x63\x74\x33\x44\x83\x49\x83\x75\x83\x57\x83\x46\x83\x4E\x83\x67\x82\xAA\x8D\xEC\x90\xAC\x82\xC5\x82\xAB\x82\xDC\x82\xB9\x82\xF1\x82\xC5\x82\xB5\x82\xBD", "\x43\x6F\x75\x6C\x64\x20\x6E\x6F\x74\x20\x63\x72\x65\x61\x74\x65\x20\x61\x20\x44\x69\x72\x65\x63\x74\x33\x44\x20\x6F\x62\x6A\x65\x63\x74\x2E", "\xCE\xDE\xB7\xA8\xB4\xB4\xBD\xA8\x20\x44\x69\x72\x65\x63\x74\x33\x44\x20\xB6\xD4\xCF\xF3", "\x44\x69\x72\x65\x63\x74\x33\x44\x20\xB0\xB4\xC3\xBC\xB8\xA6\x20\xBB\xFD\xBC\xBA\xC7\xD2\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9", "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xF1\xEE\xE7\xE4\xE0\xF2\xFC\x20\xEE\xE1\xFA\xE5\xEA\xF2\x20\x44\x69\x72\x65\x63\x74\x33\x44\x2E", "\x49\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x20\x64\x65\x20\x63\x72\xE9\x65\x72\x20\x75\x6E\x20\x6F\x62\x6A\x65\x74\x20\x44\x69\x72\x65\x63\x74\x33\x44\x2E", "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x63\x72\x65\x61\x72\x20\x65\x6C\x20\x6F\x62\x6A\x65\x74\x6F\x20\x44\x69\x72\x65\x63\x74\x33\x44\x2E"}},
    {{"\x83\x66\x83\x42\x83\x58\x83\x76\x83\x8C\x83\x43\x83\x41\x83\x5F\x83\x76\x83\x5E\x8F\xEE\x95\xF1\x82\xAA\x8E\xE6\x93\xBE\x82\xC5\x82\xAB\x82\xDC\x82\xB9\x82\xF1", "\x43\x6F\x75\x6C\x64\x20\x6E\x6F\x74\x20\x72\x65\x74\x72\x69\x65\x76\x65\x20\x64\x69\x73\x70\x6C\x61\x79\x20\x61\x64\x61\x70\x74\x65\x72\x20\x69\x6E\x66\x6F\x72\x6D\x61\x74\x69\x6F\x6E\x2E", "\xCE\xDE\xB7\xA8\xBB\xF1\xC8\xA1\xCF\xD4\xCA\xBE\xCA\xCA\xC5\xE4\xC6\xF7\xD0\xC5\xCF\xA2", "\xB5\xF0\xBD\xBA\xC7\xC3\xB7\xB9\xC0\xCC\x20\xBE\xEE\xB4\xF0\xC5\xCD\x20\xC1\xA4\xBA\xB8\xB8\xA6\x20\xB0\xA1\xC1\xAE\xBF\xC3\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9", "\xCD\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xEF\xEE\xEB\xF3\xF7\xE8\xF2\xFC\x20\xF1\xE2\xE5\xE4\xE5\xED\xE8\xFF\x20\xEE\x20\xE2\xE8\xE4\xE5\xEE\xE0\xE4\xE0\xEF\xF2\xE5\xF0\xE5\x2E", "\x49\x6D\x70\x6F\x73\x73\x69\x62\x6C\x65\x20\x64\x65\x20\x6C\x69\x72\x65\x20\x6C\x65\x73\x20\x69\x6E\x66\x6F\x72\x6D\x61\x74\x69\x6F\x6E\x73\x20\x64\x65\x20\x6C\x61\x20\x63\x61\x72\x74\x65\x20\x67\x72\x61\x70\x68\x69\x71\x75\x65\x2E", "\x4E\x6F\x20\x73\x65\x20\x70\x75\x64\x6F\x20\x6F\x62\x74\x65\x6E\x65\x72\x20\x6C\x61\x20\x69\x6E\x66\x6F\x72\x6D\x61\x63\x69\xF3\x6E\x20\x64\x65\x6C\x20\x61\x64\x61\x70\x74\x61\x64\x6F\x72\x20\x64\x65\x20\x70\x61\x6E\x74\x61\x6C\x6C\x61\x2E"}},
    {{"\x82\xB1\x82\xCC\x8A\xC2\x8B\xAB\x82\xC5\x82\xCD\x44\x69\x72\x65\x63\x74\x33\x44\x82\xAA\x8E\x67\x97\x70\x82\xC5\x82\xAB\x82\xDC\x82\xB9\x82\xF1", "\x44\x69\x72\x65\x63\x74\x33\x44\x20\x69\x73\x20\x75\x6E\x61\x76\x61\x69\x6C\x61\x62\x6C\x65\x20\x6F\x6E\x20\x74\x68\x69\x73\x20\x73\x79\x73\x74\x65\x6D\x2E", "\xB5\xB1\xC7\xB0\xBB\xB7\xBE\xB3\xCE\xDE\xB7\xA8\xCA\xB9\xD3\xC3\x20\x44\x69\x72\x65\x63\x74\x33\x44", "\xC0\xCC\x20\xC8\xAF\xB0\xE6\xBF\xA1\xBC\xAD\xB4\xC2\x20\x44\x69\x72\x65\x63\x74\x33\x44\xB8\xA6\x20\xBB\xE7\xBF\xEB\xC7\xD2\x20\xBC\xF6\x20\xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9", "\x44\x69\x72\x65\x63\x74\x33\x44\x20\xED\xE5\xE4\xEE\xF1\xF2\xF3\xEF\xE5\xED\x20\xE2\x20\xE4\xE0\xED\xED\xEE\xE9\x20\xF1\xE8\xF1\xF2\xE5\xEC\xE5\x2E", "\x44\x69\x72\x65\x63\x74\x33\x44\x20\x6E\x27\x65\x73\x74\x20\x70\x61\x73\x20\x64\x69\x73\x70\x6F\x6E\x69\x62\x6C\x65\x20\x73\x75\x72\x20\x63\x65\x20\x73\x79\x73\x74\xE8\x6D\x65\x2E", "\x44\x69\x72\x65\x63\x74\x33\x44\x20\x6E\x6F\x20\x65\x73\x74\xE1\x20\x64\x69\x73\x70\x6F\x6E\x69\x62\x6C\x65\x20\x65\x6E\x20\x65\x73\x74\x65\x20\x73\x69\x73\x74\x65\x6D\x61\x2E"}},
};
static_assert(windowsText[0].operand == 0x005A45 && windowsText[0].literal == 0x181F1C && windowsText[0].use == TextUse::Format && windowsText[0].stockLength == 0 && strings[0].value[1] == windowsText[0].eng && strings[0].value[2] == windowsText[0].zh && strings[0].value[3] == windowsText[0].kor && strings[0].value[4] == windowsText[0].rus && strings[0].value[5] == windowsText[0].fra && strings[0].value[6] == windowsText[0].spa);
static_assert(windowsText[1].operand == 0x005A69 && windowsText[1].literal == 0x181F30 && windowsText[1].use == TextUse::Caption && windowsText[1].stockLength == 0 && strings[1].value[1] == windowsText[1].eng && strings[1].value[2] == windowsText[1].zh && strings[1].value[3] == windowsText[1].kor && strings[1].value[4] == windowsText[1].rus && strings[1].value[5] == windowsText[1].fra && strings[1].value[6] == windowsText[1].spa);
static_assert(windowsText[2].operand == 0x05EF36 && windowsText[2].literal == 0x185654 && windowsText[2].use == TextUse::Counted && windowsText[2].stockLength == 12 && strings[2].value[1] == windowsText[2].eng && strings[2].value[2] == windowsText[2].zh && strings[2].value[3] == windowsText[2].kor && strings[2].value[4] == windowsText[2].rus && strings[2].value[5] == windowsText[2].fra && strings[2].value[6] == windowsText[2].spa);
static_assert(windowsText[3].operand == 0x05EF42 && windowsText[3].literal == 0x185644 && windowsText[3].use == TextUse::Counted && windowsText[3].stockLength == 14 && strings[3].value[1] == windowsText[3].eng && strings[3].value[2] == windowsText[3].zh && strings[3].value[3] == windowsText[3].kor && strings[3].value[4] == windowsText[3].rus && strings[3].value[5] == windowsText[3].fra && strings[3].value[6] == windowsText[3].spa);
static_assert(windowsText[4].operand == 0x05EF54 && windowsText[4].literal == 0x185630 && windowsText[4].use == TextUse::Counted && windowsText[4].stockLength == 16 && strings[4].value[1] == windowsText[4].eng && strings[4].value[2] == windowsText[4].zh && strings[4].value[3] == windowsText[4].kor && strings[4].value[4] == windowsText[4].rus && strings[4].value[5] == windowsText[4].fra && strings[4].value[6] == windowsText[4].spa);
static_assert(windowsText[5].operand == 0x05EF66 && windowsText[5].literal == 0x185670 && windowsText[5].use == TextUse::Counted && windowsText[5].stockLength == 18 && strings[5].value[1] == windowsText[5].eng && strings[5].value[2] == windowsText[5].zh && strings[5].value[3] == windowsText[5].kor && strings[5].value[4] == windowsText[5].rus && strings[5].value[5] == windowsText[5].fra && strings[5].value[6] == windowsText[5].spa);
static_assert(windowsText[6].operand == 0x07E9DD && windowsText[6].literal == 0x1865B8 && windowsText[6].use == TextUse::Counted && windowsText[6].stockLength == 56 && strings[6].value[1] == windowsText[6].eng && strings[6].value[2] == windowsText[6].zh && strings[6].value[3] == windowsText[6].kor && strings[6].value[4] == windowsText[6].rus && strings[6].value[5] == windowsText[6].fra && strings[6].value[6] == windowsText[6].spa);
static_assert(windowsText[7].operand == 0x07E9E9 && windowsText[7].literal == 0x1865F4 && windowsText[7].use == TextUse::Counted && windowsText[7].stockLength == 58 && strings[7].value[1] == windowsText[7].eng && strings[7].value[2] == windowsText[7].zh && strings[7].value[3] == windowsText[7].kor && strings[7].value[4] == windowsText[7].rus && strings[7].value[5] == windowsText[7].fra && strings[7].value[6] == windowsText[7].spa);
static_assert(windowsText[8].operand == 0x07E9F8 && windowsText[8].literal == 0x186630 && windowsText[8].use == TextUse::Counted && windowsText[8].stockLength == 60 && strings[8].value[1] == windowsText[8].eng && strings[8].value[2] == windowsText[8].zh && strings[8].value[3] == windowsText[8].kor && strings[8].value[4] == windowsText[8].rus && strings[8].value[5] == windowsText[8].fra && strings[8].value[6] == windowsText[8].spa);
static_assert(windowsText[9].operand == 0x07EA0A && windowsText[9].literal == 0x186670 && windowsText[9].use == TextUse::Counted && windowsText[9].stockLength == 62 && strings[9].value[1] == windowsText[9].eng && strings[9].value[2] == windowsText[9].zh && strings[9].value[3] == windowsText[9].kor && strings[9].value[4] == windowsText[9].rus && strings[9].value[5] == windowsText[9].fra && strings[9].value[6] == windowsText[9].spa);
static_assert(windowsText[10].operand == 0x085084 && windowsText[10].literal == 0x1869A8 && windowsText[10].use == TextUse::Prompt && windowsText[10].stockLength == 0 && strings[10].value[1] == windowsText[10].eng && strings[10].value[2] == windowsText[10].zh && strings[10].value[3] == windowsText[10].kor && strings[10].value[4] == windowsText[10].rus && strings[10].value[5] == windowsText[10].fra && strings[10].value[6] == windowsText[10].spa);
static_assert(windowsText[11].operand == 0x0850A7 && windowsText[11].literal == 0x186930 && windowsText[11].use == TextUse::Prompt && windowsText[11].stockLength == 0 && strings[11].value[1] == windowsText[11].eng && strings[11].value[2] == windowsText[11].zh && strings[11].value[3] == windowsText[11].kor && strings[11].value[4] == windowsText[11].rus && strings[11].value[5] == windowsText[11].fra && strings[11].value[6] == windowsText[11].spa);
static_assert(windowsText[12].operand == 0x089B30 && windowsText[12].literal == 0x186EEC && windowsText[12].use == TextUse::Prompt && windowsText[12].stockLength == 0 && strings[12].value[1] == windowsText[12].eng && strings[12].value[2] == windowsText[12].zh && strings[12].value[3] == windowsText[12].kor && strings[12].value[4] == windowsText[12].rus && strings[12].value[5] == windowsText[12].fra && strings[12].value[6] == windowsText[12].spa);
static_assert(windowsText[13].operand == 0x091499 && windowsText[13].literal == 0x1869A8 && windowsText[13].use == TextUse::Prompt && windowsText[13].stockLength == 0 && strings[13].value[1] == windowsText[13].eng && strings[13].value[2] == windowsText[13].zh && strings[13].value[3] == windowsText[13].kor && strings[13].value[4] == windowsText[13].rus && strings[13].value[5] == windowsText[13].fra && strings[13].value[6] == windowsText[13].spa);
static_assert(windowsText[14].operand == 0x096962 && windowsText[14].literal == 0x187450 && windowsText[14].use == TextUse::Counted && windowsText[14].stockLength == 27 && strings[14].value[1] == windowsText[14].eng && strings[14].value[2] == windowsText[14].zh && strings[14].value[3] == windowsText[14].kor && strings[14].value[4] == windowsText[14].rus && strings[14].value[5] == windowsText[14].fra && strings[14].value[6] == windowsText[14].spa);
static_assert(windowsText[15].operand == 0x096970 && windowsText[15].literal == 0x187404 && windowsText[15].use == TextUse::Counted && windowsText[15].stockLength == 35 && strings[15].value[1] == windowsText[15].eng && strings[15].value[2] == windowsText[15].zh && strings[15].value[3] == windowsText[15].kor && strings[15].value[4] == windowsText[15].rus && strings[15].value[5] == windowsText[15].fra && strings[15].value[6] == windowsText[15].spa);
static_assert(windowsText[16].operand == 0x096AFF && windowsText[16].literal == 0x18742C && windowsText[16].use == TextUse::Counted && windowsText[16].stockLength == 6 && strings[16].value[1] == windowsText[16].eng && strings[16].value[2] == windowsText[16].zh && strings[16].value[3] == windowsText[16].kor && strings[16].value[4] == windowsText[16].rus && strings[16].value[5] == windowsText[16].fra && strings[16].value[6] == windowsText[16].spa);
static_assert(windowsText[17].operand == 0x096B64 && windowsText[17].literal == 0x1874AC && windowsText[17].use == TextUse::Counted && windowsText[17].stockLength == 12 && strings[17].value[1] == windowsText[17].eng && strings[17].value[2] == windowsText[17].zh && strings[17].value[3] == windowsText[17].kor && strings[17].value[4] == windowsText[17].rus && strings[17].value[5] == windowsText[17].fra && strings[17].value[6] == windowsText[17].spa);
static_assert(windowsText[18].operand == 0x096BC6 && windowsText[18].literal == 0x1874A4 && windowsText[18].use == TextUse::Counted && windowsText[18].stockLength == 6 && strings[18].value[1] == windowsText[18].eng && strings[18].value[2] == windowsText[18].zh && strings[18].value[3] == windowsText[18].kor && strings[18].value[4] == windowsText[18].rus && strings[18].value[5] == windowsText[18].fra && strings[18].value[6] == windowsText[18].spa);
static_assert(windowsText[19].operand == 0x096C28 && windowsText[19].literal == 0x1874BC && windowsText[19].use == TextUse::Counted && windowsText[19].stockLength == 8 && strings[19].value[1] == windowsText[19].eng && strings[19].value[2] == windowsText[19].zh && strings[19].value[3] == windowsText[19].kor && strings[19].value[4] == windowsText[19].rus && strings[19].value[5] == windowsText[19].fra && strings[19].value[6] == windowsText[19].spa);
static_assert(windowsText[20].operand == 0x096C8A && windowsText[20].literal == 0x18747C && windowsText[20].use == TextUse::Counted && windowsText[20].stockLength == 4 && strings[20].value[1] == windowsText[20].eng && strings[20].value[2] == windowsText[20].zh && strings[20].value[3] == windowsText[20].kor && strings[20].value[4] == windowsText[20].rus && strings[20].value[5] == windowsText[20].fra && strings[20].value[6] == windowsText[20].spa);
static_assert(windowsText[21].operand == 0x096CEC && windowsText[21].literal == 0x187474 && windowsText[21].use == TextUse::Counted && windowsText[21].stockLength == 4 && strings[21].value[1] == windowsText[21].eng && strings[21].value[2] == windowsText[21].zh && strings[21].value[3] == windowsText[21].kor && strings[21].value[4] == windowsText[21].rus && strings[21].value[5] == windowsText[21].fra && strings[21].value[6] == windowsText[21].spa);
static_assert(windowsText[22].operand == 0x096D4E && windowsText[22].literal == 0x187484 && windowsText[22].use == TextUse::Counted && windowsText[22].stockLength == 10 && strings[22].value[1] == windowsText[22].eng && strings[22].value[2] == windowsText[22].zh && strings[22].value[3] == windowsText[22].kor && strings[22].value[4] == windowsText[22].rus && strings[22].value[5] == windowsText[22].fra && strings[22].value[6] == windowsText[22].spa);
static_assert(windowsText[23].operand == 0x096DB0 && windowsText[23].literal == 0x187500 && windowsText[23].use == TextUse::Counted && windowsText[23].stockLength == 8 && strings[23].value[1] == windowsText[23].eng && strings[23].value[2] == windowsText[23].zh && strings[23].value[3] == windowsText[23].kor && strings[23].value[4] == windowsText[23].rus && strings[23].value[5] == windowsText[23].fra && strings[23].value[6] == windowsText[23].spa);
static_assert(windowsText[24].operand == 0x096E12 && windowsText[24].literal == 0x187514 && windowsText[24].use == TextUse::Counted && windowsText[24].stockLength == 8 && strings[24].value[1] == windowsText[24].eng && strings[24].value[2] == windowsText[24].zh && strings[24].value[3] == windowsText[24].kor && strings[24].value[4] == windowsText[24].rus && strings[24].value[5] == windowsText[24].fra && strings[24].value[6] == windowsText[24].spa);
static_assert(windowsText[25].operand == 0x096E74 && windowsText[25].literal == 0x1874D0 && windowsText[25].use == TextUse::Counted && windowsText[25].stockLength == 12 && strings[25].value[1] == windowsText[25].eng && strings[25].value[2] == windowsText[25].zh && strings[25].value[3] == windowsText[25].kor && strings[25].value[4] == windowsText[25].rus && strings[25].value[5] == windowsText[25].fra && strings[25].value[6] == windowsText[25].spa);
static_assert(windowsText[26].operand == 0x096ED6 && windowsText[26].literal == 0x1874E8 && windowsText[26].use == TextUse::Counted && windowsText[26].stockLength == 12 && strings[26].value[1] == windowsText[26].eng && strings[26].value[2] == windowsText[26].zh && strings[26].value[3] == windowsText[26].kor && strings[26].value[4] == windowsText[26].rus && strings[26].value[5] == windowsText[26].fra && strings[26].value[6] == windowsText[26].spa);
static_assert(windowsText[27].operand == 0x096F38 && windowsText[27].literal == 0x187554 && windowsText[27].use == TextUse::Counted && windowsText[27].stockLength == 12 && strings[27].value[1] == windowsText[27].eng && strings[27].value[2] == windowsText[27].zh && strings[27].value[3] == windowsText[27].kor && strings[27].value[4] == windowsText[27].rus && strings[27].value[5] == windowsText[27].fra && strings[27].value[6] == windowsText[27].spa);
static_assert(windowsText[28].operand == 0x096F9A && windowsText[28].literal == 0x18756C && windowsText[28].use == TextUse::Counted && windowsText[28].stockLength == 16 && strings[28].value[1] == windowsText[28].eng && strings[28].value[2] == windowsText[28].zh && strings[28].value[3] == windowsText[28].kor && strings[28].value[4] == windowsText[28].rus && strings[28].value[5] == windowsText[28].fra && strings[28].value[6] == windowsText[28].spa);
static_assert(windowsText[29].operand == 0x096FFC && windowsText[29].literal == 0x187528 && windowsText[29].use == TextUse::Counted && windowsText[29].stockLength == 8 && strings[29].value[1] == windowsText[29].eng && strings[29].value[2] == windowsText[29].zh && strings[29].value[3] == windowsText[29].kor && strings[29].value[4] == windowsText[29].rus && strings[29].value[5] == windowsText[29].fra && strings[29].value[6] == windowsText[29].spa);
static_assert(windowsText[30].operand == 0x09705E && windowsText[30].literal == 0x187540 && windowsText[30].use == TextUse::Counted && windowsText[30].stockLength == 10 && strings[30].value[1] == windowsText[30].eng && strings[30].value[2] == windowsText[30].zh && strings[30].value[3] == windowsText[30].kor && strings[30].value[4] == windowsText[30].rus && strings[30].value[5] == windowsText[30].fra && strings[30].value[6] == windowsText[30].spa);
static_assert(windowsText[31].operand == 0x0970C0 && windowsText[31].literal == 0x1875B0 && windowsText[31].use == TextUse::Counted && windowsText[31].stockLength == 8 && strings[31].value[1] == windowsText[31].eng && strings[31].value[2] == windowsText[31].zh && strings[31].value[3] == windowsText[31].kor && strings[31].value[4] == windowsText[31].rus && strings[31].value[5] == windowsText[31].fra && strings[31].value[6] == windowsText[31].spa);
static_assert(windowsText[32].operand == 0x097116 && windowsText[32].literal == 0x1875C4 && windowsText[32].use == TextUse::CString && windowsText[32].stockLength == 0 && strings[32].value[1] == windowsText[32].eng && strings[32].value[2] == windowsText[32].zh && strings[32].value[3] == windowsText[32].kor && strings[32].value[4] == windowsText[32].rus && strings[32].value[5] == windowsText[32].fra && strings[32].value[6] == windowsText[32].spa);
static_assert(windowsText[33].operand == 0x09713E && windowsText[33].literal == 0x187590 && windowsText[33].use == TextUse::CString && windowsText[33].stockLength == 0 && strings[33].value[1] == windowsText[33].eng && strings[33].value[2] == windowsText[33].zh && strings[33].value[3] == windowsText[33].kor && strings[33].value[4] == windowsText[33].rus && strings[33].value[5] == windowsText[33].fra && strings[33].value[6] == windowsText[33].spa);
static_assert(windowsText[34].operand == 0x097166 && windowsText[34].literal == 0x1875A0 && windowsText[34].use == TextUse::CString && windowsText[34].stockLength == 0 && strings[34].value[1] == windowsText[34].eng && strings[34].value[2] == windowsText[34].zh && strings[34].value[3] == windowsText[34].kor && strings[34].value[4] == windowsText[34].rus && strings[34].value[5] == windowsText[34].fra && strings[34].value[6] == windowsText[34].spa);
static_assert(windowsText[35].operand == 0x09718E && windowsText[35].literal == 0x18760C && windowsText[35].use == TextUse::CString && windowsText[35].stockLength == 0 && strings[35].value[1] == windowsText[35].eng && strings[35].value[2] == windowsText[35].zh && strings[35].value[3] == windowsText[35].kor && strings[35].value[4] == windowsText[35].rus && strings[35].value[5] == windowsText[35].fra && strings[35].value[6] == windowsText[35].spa);
static_assert(windowsText[36].operand == 0x0971B6 && windowsText[36].literal == 0x187620 && windowsText[36].use == TextUse::CString && windowsText[36].stockLength == 0 && strings[36].value[1] == windowsText[36].eng && strings[36].value[2] == windowsText[36].zh && strings[36].value[3] == windowsText[36].kor && strings[36].value[4] == windowsText[36].rus && strings[36].value[5] == windowsText[36].fra && strings[36].value[6] == windowsText[36].spa);
static_assert(windowsText[37].operand == 0x0971DE && windowsText[37].literal == 0x1875E0 && windowsText[37].use == TextUse::CString && windowsText[37].stockLength == 0 && strings[37].value[1] == windowsText[37].eng && strings[37].value[2] == windowsText[37].zh && strings[37].value[3] == windowsText[37].kor && strings[37].value[4] == windowsText[37].rus && strings[37].value[5] == windowsText[37].fra && strings[37].value[6] == windowsText[37].spa);
static_assert(windowsText[38].operand == 0x097206 && windowsText[38].literal == 0x1875F0 && windowsText[38].use == TextUse::CString && windowsText[38].stockLength == 0 && strings[38].value[1] == windowsText[38].eng && strings[38].value[2] == windowsText[38].zh && strings[38].value[3] == windowsText[38].kor && strings[38].value[4] == windowsText[38].rus && strings[38].value[5] == windowsText[38].fra && strings[38].value[6] == windowsText[38].spa);
static_assert(windowsText[39].operand == 0x09722E && windowsText[39].literal == 0x187660 && windowsText[39].use == TextUse::CString && windowsText[39].stockLength == 0 && strings[39].value[1] == windowsText[39].eng && strings[39].value[2] == windowsText[39].zh && strings[39].value[3] == windowsText[39].kor && strings[39].value[4] == windowsText[39].rus && strings[39].value[5] == windowsText[39].fra && strings[39].value[6] == windowsText[39].spa);
static_assert(windowsText[40].operand == 0x097256 && windowsText[40].literal == 0x187674 && windowsText[40].use == TextUse::CString && windowsText[40].stockLength == 0 && strings[40].value[1] == windowsText[40].eng && strings[40].value[2] == windowsText[40].zh && strings[40].value[3] == windowsText[40].kor && strings[40].value[4] == windowsText[40].rus && strings[40].value[5] == windowsText[40].fra && strings[40].value[6] == windowsText[40].spa);
static_assert(windowsText[41].operand == 0x09727E && windowsText[41].literal == 0x187630 && windowsText[41].use == TextUse::CString && windowsText[41].stockLength == 0 && strings[41].value[1] == windowsText[41].eng && strings[41].value[2] == windowsText[41].zh && strings[41].value[3] == windowsText[41].kor && strings[41].value[4] == windowsText[41].rus && strings[41].value[5] == windowsText[41].fra && strings[41].value[6] == windowsText[41].spa);
static_assert(windowsText[42].operand == 0x0972A6 && windowsText[42].literal == 0x187650 && windowsText[42].use == TextUse::CString && windowsText[42].stockLength == 0 && strings[42].value[1] == windowsText[42].eng && strings[42].value[2] == windowsText[42].zh && strings[42].value[3] == windowsText[42].kor && strings[42].value[4] == windowsText[42].rus && strings[42].value[5] == windowsText[42].fra && strings[42].value[6] == windowsText[42].spa);
static_assert(windowsText[43].operand == 0x0972CE && windowsText[43].literal == 0x1876D0 && windowsText[43].use == TextUse::CString && windowsText[43].stockLength == 0 && strings[43].value[1] == windowsText[43].eng && strings[43].value[2] == windowsText[43].zh && strings[43].value[3] == windowsText[43].kor && strings[43].value[4] == windowsText[43].rus && strings[43].value[5] == windowsText[43].fra && strings[43].value[6] == windowsText[43].spa);
static_assert(windowsText[44].operand == 0x0972F6 && windowsText[44].literal == 0x1876EC && windowsText[44].use == TextUse::CString && windowsText[44].stockLength == 0 && strings[44].value[1] == windowsText[44].eng && strings[44].value[2] == windowsText[44].zh && strings[44].value[3] == windowsText[44].kor && strings[44].value[4] == windowsText[44].rus && strings[44].value[5] == windowsText[44].fra && strings[44].value[6] == windowsText[44].spa);
static_assert(windowsText[45].operand == 0x09731E && windowsText[45].literal == 0x187690 && windowsText[45].use == TextUse::CString && windowsText[45].stockLength == 0 && strings[45].value[1] == windowsText[45].eng && strings[45].value[2] == windowsText[45].zh && strings[45].value[3] == windowsText[45].kor && strings[45].value[4] == windowsText[45].rus && strings[45].value[5] == windowsText[45].fra && strings[45].value[6] == windowsText[45].spa);
static_assert(windowsText[46].operand == 0x097343 && windowsText[46].literal == 0x1876AC && windowsText[46].use == TextUse::CString && windowsText[46].stockLength == 0 && strings[46].value[1] == windowsText[46].eng && strings[46].value[2] == windowsText[46].zh && strings[46].value[3] == windowsText[46].kor && strings[46].value[4] == windowsText[46].rus && strings[46].value[5] == windowsText[46].fra && strings[46].value[6] == windowsText[46].spa);
static_assert(windowsText[47].operand == 0x097365 && windowsText[47].literal == 0x187698 && windowsText[47].use == TextUse::CString && windowsText[47].stockLength == 0 && strings[47].value[1] == windowsText[47].eng && strings[47].value[2] == windowsText[47].zh && strings[47].value[3] == windowsText[47].kor && strings[47].value[4] == windowsText[47].rus && strings[47].value[5] == windowsText[47].fra && strings[47].value[6] == windowsText[47].spa);
static_assert(windowsText[48].operand == 0x097865 && windowsText[48].literal == 0x187698 && windowsText[48].use == TextUse::CString && windowsText[48].stockLength == 0 && strings[48].value[1] == windowsText[48].eng && strings[48].value[2] == windowsText[48].zh && strings[48].value[3] == windowsText[48].kor && strings[48].value[4] == windowsText[48].rus && strings[48].value[5] == windowsText[48].fra && strings[48].value[6] == windowsText[48].spa);
static_assert(windowsText[49].operand == 0x097E13 && windowsText[49].literal == 0x187830 && windowsText[49].use == TextUse::ReplayError && windowsText[49].stockLength == 255 && strings[49].value[1] == windowsText[49].eng && strings[49].value[2] == windowsText[49].zh && strings[49].value[3] == windowsText[49].kor && strings[49].value[4] == windowsText[49].rus && strings[49].value[5] == windowsText[49].fra && strings[49].value[6] == windowsText[49].spa);
static_assert(windowsText[50].operand == 0x097E3E && windowsText[50].literal == 0x187890 && windowsText[50].use == TextUse::ReplayError && windowsText[50].stockLength == 0 && strings[50].value[1] == windowsText[50].eng && strings[50].value[2] == windowsText[50].zh && strings[50].value[3] == windowsText[50].kor && strings[50].value[4] == windowsText[50].rus && strings[50].value[5] == windowsText[50].fra && strings[50].value[6] == windowsText[50].spa);
static_assert(windowsText[51].operand == 0x097E45 && windowsText[51].literal == 0x187870 && windowsText[51].use == TextUse::ReplayError && windowsText[51].stockLength == 0 && strings[51].value[1] == windowsText[51].eng && strings[51].value[2] == windowsText[51].zh && strings[51].value[3] == windowsText[51].kor && strings[51].value[4] == windowsText[51].rus && strings[51].value[5] == windowsText[51].fra && strings[51].value[6] == windowsText[51].spa);
static_assert(windowsText[52].operand == 0x097E52 && windowsText[52].literal == 0x1877E0 && windowsText[52].use == TextUse::ReplayError && windowsText[52].stockLength == 255 && strings[52].value[1] == windowsText[52].eng && strings[52].value[2] == windowsText[52].zh && strings[52].value[3] == windowsText[52].kor && strings[52].value[4] == windowsText[52].rus && strings[52].value[5] == windowsText[52].fra && strings[52].value[6] == windowsText[52].spa);
static_assert(windowsText[53].operand == 0x098862 && windowsText[53].literal == 0x187900 && windowsText[53].use == TextUse::ReplayError && windowsText[53].stockLength == 0 && strings[53].value[1] == windowsText[53].eng && strings[53].value[2] == windowsText[53].zh && strings[53].value[3] == windowsText[53].kor && strings[53].value[4] == windowsText[53].rus && strings[53].value[5] == windowsText[53].fra && strings[53].value[6] == windowsText[53].spa);
static_assert(windowsText[54].operand == 0x09DE23 && windowsText[54].literal == 0x187AE4 && windowsText[54].use == TextUse::ReplayError && windowsText[54].stockLength == 0 && strings[54].value[1] == windowsText[54].eng && strings[54].value[2] == windowsText[54].zh && strings[54].value[3] == windowsText[54].kor && strings[54].value[4] == windowsText[54].rus && strings[54].value[5] == windowsText[54].fra && strings[54].value[6] == windowsText[54].spa);
static_assert(windowsText[55].operand == 0x0F0A7D && windowsText[55].literal == 0x18A0A4 && windowsText[55].use == TextUse::Title && windowsText[55].stockLength == 13 && strings[55].value[1] == windowsText[55].eng && strings[55].value[2] == windowsText[55].zh && strings[55].value[3] == windowsText[55].kor && strings[55].value[4] == windowsText[55].rus && strings[55].value[5] == windowsText[55].fra && strings[55].value[6] == windowsText[55].spa);
static_assert(windowsText[56].operand == 0x107786 && windowsText[56].literal == 0x18AF08 && windowsText[56].use == TextUse::Error && windowsText[56].stockLength == 0 && strings[56].value[1] == windowsText[56].eng && strings[56].value[2] == windowsText[56].zh && strings[56].value[3] == windowsText[56].kor && strings[56].value[4] == windowsText[56].rus && strings[56].value[5] == windowsText[56].fra && strings[56].value[6] == windowsText[56].spa);
static_assert(windowsText[57].operand == 0x10EAE6 && windowsText[57].literal == 0x18B14C && windowsText[57].use == TextUse::Error && windowsText[57].stockLength == 0 && strings[57].value[1] == windowsText[57].eng && strings[57].value[2] == windowsText[57].zh && strings[57].value[3] == windowsText[57].kor && strings[57].value[4] == windowsText[57].rus && strings[57].value[5] == windowsText[57].fra && strings[57].value[6] == windowsText[57].spa);
static_assert(windowsText[58].operand == 0x10EC57 && windowsText[58].literal == 0x18B178 && windowsText[58].use == TextUse::Error && windowsText[58].stockLength == 0 && strings[58].value[1] == windowsText[58].eng && strings[58].value[2] == windowsText[58].zh && strings[58].value[3] == windowsText[58].kor && strings[58].value[4] == windowsText[58].rus && strings[58].value[5] == windowsText[58].fra && strings[58].value[6] == windowsText[58].spa);
static_assert(windowsText[59].operand == 0x10ED1E && windowsText[59].literal == 0x18B1A4 && windowsText[59].use == TextUse::Error && windowsText[59].stockLength == 0 && strings[59].value[1] == windowsText[59].eng && strings[59].value[2] == windowsText[59].zh && strings[59].value[3] == windowsText[59].kor && strings[59].value[4] == windowsText[59].rus && strings[59].value[5] == windowsText[59].fra && strings[59].value[6] == windowsText[59].spa);
// Metadata for the installer. 052140 appends to the existing string, 003F50 assigns.
struct CountedSite { unsigned index; DWORD operand, callRva, targetRva; };
inline constexpr CountedSite countedSites[] = {
    {2, 0x05EF36, 0x05EF3A, 0x003F50},
    {3, 0x05EF42, 0x05EF4C, 0x003F50},
    {4, 0x05EF54, 0x05EF5E, 0x003F50},
    {5, 0x05EF66, 0x05EF70, 0x003F50},
    {6, 0x07E9DD, 0x07E9E1, 0x003F50},
    {7, 0x07E9E9, 0x07E9F0, 0x003F50},
    {8, 0x07E9F8, 0x07EA02, 0x003F50},
    {9, 0x07EA0A, 0x07EA14, 0x003F50},
    {14, 0x096962, 0x096977, 0x052140},
    {15, 0x096970, 0x096977, 0x052140},
    {16, 0x096AFF, 0x096B1E, 0x003F50},
    {17, 0x096B64, 0x096B83, 0x003F50},
    {18, 0x096BC6, 0x096BE5, 0x003F50},
    {19, 0x096C28, 0x096C47, 0x003F50},
    {20, 0x096C8A, 0x096CA9, 0x003F50},
    {21, 0x096CEC, 0x096D0B, 0x003F50},
    {22, 0x096D4E, 0x096D6D, 0x003F50},
    {23, 0x096DB0, 0x096DCF, 0x003F50},
    {24, 0x096E12, 0x096E31, 0x003F50},
    {25, 0x096E74, 0x096E93, 0x003F50},
    {26, 0x096ED6, 0x096EF5, 0x003F50},
    {27, 0x096F38, 0x096F57, 0x003F50},
    {28, 0x096F9A, 0x096FB9, 0x003F50},
    {29, 0x096FFC, 0x09701B, 0x003F50},
    {30, 0x09705E, 0x09707D, 0x003F50},
    {31, 0x0970C0, 0x0970DF, 0x003F50},
};
static_assert(std::size(countedSites)==26);
struct MenuItem { unsigned id; const char *symbol, *action, *mode; };
inline constexpr MenuItem items[] = {
    {138, "SIMPLIFIED_CHINESE", "SIMPLIFIED_CHINESE", "base"},
    {161, "BORDERLESS", "BORDERLESS", "base"},
    {293, "MENU_STORY", "MENU_STORY", "base"},
    {294, "STORY_MELTY", "VISUAL_NOVEL", "vn"},
    {295, "STORY_REACT", "ARCADE_REACT", "react"},
    {296, "STORY_MBAC", "ARCADE_MBAC", "mbac"},
    {297, "ARCADE_BOSS_RUSH", "ARCADE_BOSS_RUSH", "boss_rush"},
    {298, "STORY_AACC", "ARCADE_MODE", "base"},
    {299, "STORY_DRAMA", "MENU_DRAMA", "drama"},
    {300, "STORY_HEROINE12", "HEROINE12", "heroine12"},
    {301, "DRAMA_PYRAMID", "DRAMA_PYRAMID", "drama"},
    {302, "DRAMA_PYRAMID_01", "DRAMA_PYRAMID_01", "drama"},
    {303, "DRAMA_PYRAMID_02", "DRAMA_PYRAMID_02", "drama"},
    {304, "DRAMA_PYRAMID_03", "DRAMA_PYRAMID_03", "drama"},
    {305, "DRAMA_PYRAMID_04", "DRAMA_PYRAMID_04", "drama"},
    {306, "DRAMA_PYRAMID_05", "DRAMA_PYRAMID_05", "drama"},
    {307, "DRAMA_PYRAMID_06", "DRAMA_PYRAMID_06", "drama"},
    {308, "DRAMA_PYRAMID_07", "DRAMA_PYRAMID_07", "drama"},
    {309, "DRAMA_PYRAMID_08", "DRAMA_PYRAMID_08", "drama"},
    {310, "DRAMA_PYRAMID_09", "DRAMA_PYRAMID_09", "drama"},
    {311, "DRAMA_PYRAMID_10", "DRAMA_PYRAMID_10", "drama"},
    {312, "DRAMA_LADIES", "DRAMA_LADIES", "drama"},
    {313, "DRAMA_LADIES_01", "DRAMA_LADIES_01", "drama"},
    {314, "DRAMA_LADIES_02", "DRAMA_LADIES_02", "drama"},
    {315, "DRAMA_LADIES_03", "DRAMA_LADIES_03", "drama"},
    {316, "DRAMA_LADIES_04", "DRAMA_LADIES_04", "drama"},
    {317, "DRAMA_LADIES_05", "DRAMA_LADIES_05", "drama"},
    {318, "DRAMA_LADIES_06", "DRAMA_LADIES_06", "drama"},
    {319, "DRAMA_LADIES_07", "DRAMA_LADIES_07", "drama"},
    {320, "DRAMA_LADIES_08", "DRAMA_LADIES_08", "drama"},
    {321, "DRAMA_LADIES_09", "DRAMA_LADIES_09", "drama"},
    {322, "DRAMA_RADIO", "DRAMA_RADIO", "drama"},
    {323, "DRAMA_RADIO_01", "DRAMA_RADIO_01", "drama"},
    {324, "DRAMA_RADIO_02", "DRAMA_RADIO_02", "drama"},
    {325, "MENU_SURVIVAL", "MENU_SURVIVAL", "base"},
    {326, "SURVIVAL_START", "SURVIVAL_START", "base"},
    {327, "SURVIVAL_RANKING", "SURVIVAL_RANKING", "base"},
    {328, "MENU_TAG", "MENU_TAG", "base"},
    {329, "TAG_MATCHUP", "TAG_MATCHUP", "base"},
    {330, "TAG_MATCHUP_CPU", "TAG_MATCHUP_0", "base"},
    {331, "TAG_MATCHUP_2P", "TAG_MATCHUP_1", "base"},
    {332, "TAG_MATCHUP_CVC", "TAG_MATCHUP_2", "base"},
    {333, "TAG_SUDDEN_DEATH", "TAG_SUDDEN_DEATH", "base"},
    {334, "TAG_P1_KEY", "TAG_P1_KEY", "base"},
    {335, "TAG_P2_KEY", "TAG_P2_KEY", "base"},
    {336, "TAG_PRESS_KEY", "TAG_PRESS_KEY", "base"},
    {337, "TAG_START", "TAG_START", "base"},
    {338, "MENU_TEAM", "MENU_TEAM", "base"},
    {339, "TEAM_MATCHUP", "TEAM_MATCHUP", "base"},
    {340, "TEAM_MATCHUP_CPU", "TEAM_MATCHUP_0", "base"},
    {341, "TEAM_MATCHUP_2P", "TEAM_MATCHUP_1", "base"},
    {342, "TEAM_MATCHUP_COOP", "TEAM_MATCHUP_2", "base"},
    {343, "TEAM_MATCHUP_CVC", "TEAM_MATCHUP_3", "base"},
    {344, "TEAM_MATCHUP_3P", "TEAM_MATCHUP_4", "base"},
    {345, "TEAM_MATCHUP_4P", "TEAM_MATCHUP_5", "base"},
    {346, "TEAM_SUDDEN_DEATH", "TEAM_SUDDEN_DEATH", "base"},
    {347, "TEAM_TAKEOVER", "TEAM_TAKEOVER", "base"},
    {348, "TEAM_MARKERS", "TEAM_MARKERS", "base"},
    {349, "TEAM_MARKERS_AUTO", "TEAM_MARKERS_AUTO", "base"},
    {350, "TEAM_START", "TEAM_START", "base"},
    {351, "TEAM_MARKERS_ALWAYS", "TEAM_MARKERS_ALWAYS", "base"},
    {352, "KOREAN", "KOREAN", "base"},
    {353, "RUSSIAN", "RUSSIAN", "base"},
    {354, "SYSTEM_VOICE", "SYSTEM_VOICE", "base"},
    {355, "VOICE_DEFAULT", "VOICE_DEFAULT", "base"},
    {356, "VOICE_MB2002_WARAKIA", "VOICE_MB2002_WARAKIA", "base"},
    {357, "VOICE_MBAC_WLEN", "VOICE_MBAC_WLEN", "base"},
    {358, "VOICE_MBAC_ARC", "VOICE_MBAC_ARC", "base"},
    {359, "VOICE_MBAC_CIEL", "VOICE_MBAC_CIEL", "base"},
    {360, "VOICE_MBAC_AKIHA", "VOICE_MBAC_AKIHA", "base"},
    {361, "VOICE_MBAC_HISUI", "VOICE_MBAC_HISUI", "base"},
    {362, "VOICE_MBAC_KOHAKU", "VOICE_MBAC_KOHAKU", "base"},
    {363, "VOICE_MBAC_MIYAKO", "VOICE_MBAC_MIYAKO", "base"},
    {364, "VOICE_MBAC_SION", "VOICE_MBAC_SION", "base"},
    {365, "VOICE_MBAC_SATSUKI", "VOICE_MBAC_SATSUKI", "base"},
    {366, "VOICE_MBAC_AOKO", "VOICE_MBAC_AOKO", "base"},
    {367, "VOICE_MBAC_NECO", "VOICE_MBAC_NECO", "base"},
    {368, "MENU_EXTRA", "MENU_EXTRA", "base"},
    {369, "MENU_SPECIAL", "MENU_SPECIAL", "base"},
    {370, "MENU_GIANT_ATTACK", "MENU_GIANT_ATTACK", "base"},
    {371, "GIANT_ATTACK_START", "GIANT_ATTACK_START", "base"},
    {372, "GIANT_ATTACK_RANKING", "GIANT_ATTACK_RANKING", "base"},
    {373, "SPECIAL_SCENARIO", "SPECIAL_SCENARIO", "base"},
    {374, "SPECIAL_CG", "SPECIAL_CG", "base"},
    {375, "SPECIAL_MOVIES", "SPECIAL_MOVIES", "base"},
    {376, "SPECIAL_ART", "SPECIAL_ART", "base"},
    {377, "SPECIAL_MUSIC", "SPECIAL_MUSIC", "base"},
    {378, "SPECIAL_WIN_QUOTES", "SPECIAL_WIN_QUOTES", "base"},
    {379, "MENU_CUSTOM_ONLINE", "MENU_CUSTOM_ONLINE", "base"},
    {380, "FRENCH", "FRENCH", "base"},
    {381, "SPANISH", "SPANISH", "base"},
};
inline constexpr unsigned SELECT_LANGUAGEId = 65;
inline constexpr unsigned VS_RETURNId = 36;
inline constexpr unsigned DIFFICULTYId = 38;
inline constexpr unsigned CHARACTER_SELECTId = 86;
inline constexpr unsigned REPLAYId = 35;
struct Album { unsigned id, first, count; bool video; };
struct Chapter { unsigned id, album; const wchar_t* path; };
inline constexpr Album albums[] = {
    {301, 0, 10, false},
    {312, 10, 9, false},
    {322, 19, 2, true},
};
inline constexpr Chapter chapters[] = {
    {302, 0, L"pyramid/01"},
    {303, 0, L"pyramid/02"},
    {304, 0, L"pyramid/03"},
    {305, 0, L"pyramid/04"},
    {306, 0, L"pyramid/05"},
    {307, 0, L"pyramid/06"},
    {308, 0, L"pyramid/07"},
    {309, 0, L"pyramid/08"},
    {310, 0, L"pyramid/09"},
    {311, 0, L"pyramid/10"},
    {313, 1, L"ladies/01"},
    {314, 1, L"ladies/02"},
    {315, 1, L"ladies/03"},
    {316, 1, L"ladies/04"},
    {317, 1, L"ladies/05"},
    {318, 1, L"ladies/06"},
    {319, 1, L"ladies/07"},
    {320, 1, L"ladies/08"},
    {321, 1, L"ladies/09"},
    {323, 2, L"radio/01"},
    {324, 2, L"radio/02"},
};
static_assert(std::size(albums)==3 && std::size(chapters)==21);
static_assert(kSettingsAliases[0].id == 139 && std::string_view(kSettingsAliases[0].original) == "- None -");
static_assert(kSettingsAliases[1].id == 140 && std::string_view(kSettingsAliases[1].original) == "1/2");
static_assert(kSettingsAliases[2].id == 141 && std::string_view(kSettingsAliases[2].original) == "1P CONTROLLER SETTING");
static_assert(kSettingsAliases[3].id == 142 && std::string_view(kSettingsAliases[3].original) == "1P KEYBOARD SETTING");
static_assert(kSettingsAliases[4].id == 143 && std::string_view(kSettingsAliases[4].original) == "2P CONTROLLER SETTING");
static_assert(kSettingsAliases[5].id == 144 && std::string_view(kSettingsAliases[5].original) == "2P KEYBOARD SETTING");
static_assert(kSettingsAliases[6].id == 145 && std::string_view(kSettingsAliases[6].original) == "3P CONTROLLER SETTING");
static_assert(kSettingsAliases[7].id == 146 && std::string_view(kSettingsAliases[7].original) == "3P KEYBOARD SETTING");
static_assert(kSettingsAliases[8].id == 147 && std::string_view(kSettingsAliases[8].original) == "4P CONTROLLER SETTING");
static_assert(kSettingsAliases[9].id == 148 && std::string_view(kSettingsAliases[9].original) == "4P KEYBOARD SETTING");
static_assert(kSettingsAliases[10].id == 149 && std::string_view(kSettingsAliases[10].original) == "Axis_RX(+)");
static_assert(kSettingsAliases[11].id == 150 && std::string_view(kSettingsAliases[11].original) == "Axis_RX(-)");
static_assert(kSettingsAliases[12].id == 151 && std::string_view(kSettingsAliases[12].original) == "Axis_RY(+)");
static_assert(kSettingsAliases[13].id == 152 && std::string_view(kSettingsAliases[13].original) == "Axis_RY(-)");
static_assert(kSettingsAliases[14].id == 153 && std::string_view(kSettingsAliases[14].original) == "Axis_RZ(+)");
static_assert(kSettingsAliases[15].id == 154 && std::string_view(kSettingsAliases[15].original) == "Axis_RZ(-)");
static_assert(kSettingsAliases[16].id == 155 && std::string_view(kSettingsAliases[16].original) == "Axis_X(+)");
static_assert(kSettingsAliases[17].id == 156 && std::string_view(kSettingsAliases[17].original) == "Axis_X(-)");
static_assert(kSettingsAliases[18].id == 157 && std::string_view(kSettingsAliases[18].original) == "Axis_Y(+)");
static_assert(kSettingsAliases[19].id == 158 && std::string_view(kSettingsAliases[19].original) == "Axis_Y(-)");
static_assert(kSettingsAliases[20].id == 159 && std::string_view(kSettingsAliases[20].original) == "Axis_Z(+)");
static_assert(kSettingsAliases[21].id == 160 && std::string_view(kSettingsAliases[21].original) == "Axis_Z(-)");
static_assert(kSettingsAliases[22].id == 161 && std::string_view(kSettingsAliases[22].original) == "BORDERLESS");
static_assert(kSettingsAliases[23].id == 162 && std::string_view(kSettingsAliases[23].original) == "Button11");
static_assert(kSettingsAliases[24].id == 163 && std::string_view(kSettingsAliases[24].original) == "Button12");
static_assert(kSettingsAliases[25].id == 164 && std::string_view(kSettingsAliases[25].original) == "Button13");
static_assert(kSettingsAliases[26].id == 165 && std::string_view(kSettingsAliases[26].original) == "Button14");
static_assert(kSettingsAliases[27].id == 166 && std::string_view(kSettingsAliases[27].original) == "Button15");
static_assert(kSettingsAliases[28].id == 167 && std::string_view(kSettingsAliases[28].original) == "Button16");
static_assert(kSettingsAliases[29].id == 168 && std::string_view(kSettingsAliases[29].original) == "DOWN");
static_assert(kSettingsAliases[30].id == 169 && std::string_view(kSettingsAliases[30].original) == "EDGE");
static_assert(kSettingsAliases[31].id == 170 && std::string_view(kSettingsAliases[31].original) == "FAST");
static_assert(kSettingsAliases[32].id == 171 && std::string_view(kSettingsAliases[32].original) == "FASTEST");
static_assert(kSettingsAliases[33].id == 172 && std::string_view(kSettingsAliases[33].original) == "FULL");
static_assert(kSettingsAliases[34].id == 173 && std::string_view(kSettingsAliases[34].original) == "FULL SCREEN");
static_assert(kSettingsAliases[35].id == 174 && std::string_view(kSettingsAliases[35].original) == "LEFT");
static_assert(kSettingsAliases[36].id == 175 && std::string_view(kSettingsAliases[36].original) == "LINEAR");
static_assert(kSettingsAliases[37].id == 176 && std::string_view(kSettingsAliases[37].original) == "Left Alt");
static_assert(kSettingsAliases[38].id == 177 && std::string_view(kSettingsAliases[38].original) == "Left Ctrl");
static_assert(kSettingsAliases[39].id == 178 && std::string_view(kSettingsAliases[39].original) == "Left Shift");
static_assert(kSettingsAliases[40].id == 179 && std::string_view(kSettingsAliases[40].original) == "NORMAL");
static_assert(kSettingsAliases[41].id == 180 && std::string_view(kSettingsAliases[41].original) == "Num *");
static_assert(kSettingsAliases[42].id == 181 && std::string_view(kSettingsAliases[42].original) == "Num +");
static_assert(kSettingsAliases[43].id == 182 && std::string_view(kSettingsAliases[43].original) == "Num -");
static_assert(kSettingsAliases[44].id == 183 && std::string_view(kSettingsAliases[44].original) == "Num .");
static_assert(kSettingsAliases[45].id == 184 && std::string_view(kSettingsAliases[45].original) == "Num /");
static_assert(kSettingsAliases[46].id == 185 && std::string_view(kSettingsAliases[46].original) == "Num 0");
static_assert(kSettingsAliases[47].id == 186 && std::string_view(kSettingsAliases[47].original) == "Num 1");
static_assert(kSettingsAliases[48].id == 187 && std::string_view(kSettingsAliases[48].original) == "Num 2");
static_assert(kSettingsAliases[49].id == 188 && std::string_view(kSettingsAliases[49].original) == "Num 3");
static_assert(kSettingsAliases[50].id == 189 && std::string_view(kSettingsAliases[50].original) == "Num 4");
static_assert(kSettingsAliases[51].id == 190 && std::string_view(kSettingsAliases[51].original) == "Num 5");
static_assert(kSettingsAliases[52].id == 191 && std::string_view(kSettingsAliases[52].original) == "Num 6");
static_assert(kSettingsAliases[53].id == 192 && std::string_view(kSettingsAliases[53].original) == "Num 7");
static_assert(kSettingsAliases[54].id == 193 && std::string_view(kSettingsAliases[54].original) == "Num 8");
static_assert(kSettingsAliases[55].id == 194 && std::string_view(kSettingsAliases[55].original) == "Num 9");
static_assert(kSettingsAliases[56].id == 195 && std::string_view(kSettingsAliases[56].original) == "Num Enter");
static_assert(kSettingsAliases[57].id == 196 && std::string_view(kSettingsAliases[57].original) == "OFF");
static_assert(kSettingsAliases[58].id == 197 && std::string_view(kSettingsAliases[58].original) == "ON");
static_assert(kSettingsAliases[59].id == 198 && std::string_view(kSettingsAliases[59].original) == "OPTION");
static_assert(kSettingsAliases[60].id == 199 && std::string_view(kSettingsAliases[60].original) == "POV_0");
static_assert(kSettingsAliases[61].id == 200 && std::string_view(kSettingsAliases[61].original) == "POV_180");
static_assert(kSettingsAliases[62].id == 201 && std::string_view(kSettingsAliases[62].original) == "POV_270");
static_assert(kSettingsAliases[63].id == 202 && std::string_view(kSettingsAliases[63].original) == "POV_90");
static_assert(kSettingsAliases[64].id == 203 && std::string_view(kSettingsAliases[64].original) == "RIGHT");
static_assert(kSettingsAliases[65].id == 204 && std::string_view(kSettingsAliases[65].original) == "Right Alt");
static_assert(kSettingsAliases[66].id == 205 && std::string_view(kSettingsAliases[66].original) == "Right Ctrl");
static_assert(kSettingsAliases[67].id == 206 && std::string_view(kSettingsAliases[67].original) == "Right Shift");
static_assert(kSettingsAliases[68].id == 207 && std::string_view(kSettingsAliases[68].original) == "SLOW");
static_assert(kSettingsAliases[69].id == 208 && std::string_view(kSettingsAliases[69].original) == "Slider(+)");
static_assert(kSettingsAliases[70].id == 209 && std::string_view(kSettingsAliases[70].original) == "Slider(-)");
static_assert(kSettingsAliases[71].id == 210 && std::string_view(kSettingsAliases[71].original) == "Space");
static_assert(kSettingsAliases[72].id == 211 && std::string_view(kSettingsAliases[72].original) == "UP");
static_assert(kBindingAliases[0].id == 212 && std::string_view(kBindingAliases[0].original) == "A");
static_assert(kBindingAliases[1].id == 213 && std::string_view(kBindingAliases[1].original) == "A+B");
static_assert(kBindingAliases[2].id == 214 && std::string_view(kBindingAliases[2].original) == "B");
static_assert(kBindingAliases[3].id == 215 && std::string_view(kBindingAliases[3].original) == "C");
static_assert(kBindingAliases[4].id == 216 && std::string_view(kBindingAliases[4].original) == "D");
static_assert(kBindingAliases[5].id == 217 && std::string_view(kBindingAliases[5].original) == "DOWN");
static_assert(kBindingAliases[6].id == 218 && std::string_view(kBindingAliases[6].original) == "FN1");
static_assert(kBindingAliases[7].id == 219 && std::string_view(kBindingAliases[7].original) == "FN2");
static_assert(kBindingAliases[8].id == 220 && std::string_view(kBindingAliases[8].original) == "LEFT");
static_assert(kBindingAliases[9].id == 221 && std::string_view(kBindingAliases[9].original) == "QA");
static_assert(kBindingAliases[10].id == 222 && std::string_view(kBindingAliases[10].original) == "RIGHT");
static_assert(kBindingAliases[11].id == 223 && std::string_view(kBindingAliases[11].original) == "UP");
static_assert(kTrainingAliases[0].id == 224 && std::string_view(kTrainingAliases[0].original) == "(NO DATA)");
static_assert(kTrainingAliases[1].id == 225 && std::string_view(kTrainingAliases[1].original) == "ACTION A");
static_assert(kTrainingAliases[2].id == 226 && std::string_view(kTrainingAliases[2].original) == "ACTION B");
static_assert(kTrainingAliases[3].id == 227 && std::string_view(kTrainingAliases[3].original) == "ACTION C");
static_assert(kTrainingAliases[4].id == 228 && std::string_view(kTrainingAliases[4].original) == "ACTION D");
static_assert(kTrainingAliases[5].id == 229 && std::string_view(kTrainingAliases[5].original) == "ALL");
static_assert(kTrainingAliases[6].id == 230 && std::string_view(kTrainingAliases[6].original) == "ALL GUARD");
static_assert(kTrainingAliases[7].id == 231 && std::string_view(kTrainingAliases[7].original) == "ALL SHIELD");
static_assert(kTrainingAliases[8].id == 232 && std::string_view(kTrainingAliases[8].original) == "ALL-FAST FRAME");
static_assert(kTrainingAliases[9].id == 233 && std::string_view(kTrainingAliases[9].original) == "ALL-LATE FRAME");
static_assert(kTrainingAliases[10].id == 234 && std::string_view(kTrainingAliases[10].original) == "ALL-RANDOM FRAME");
static_assert(kTrainingAliases[11].id == 235 && std::string_view(kTrainingAliases[11].original) == "BACK");
static_assert(kTrainingAliases[12].id == 236 && std::string_view(kTrainingAliases[12].original) == "BATTLE SETTING MENU");
static_assert(kTrainingAliases[13].id == 237 && std::string_view(kTrainingAliases[13].original) == "COMBO");
static_assert(kTrainingAliases[14].id == 238 && std::string_view(kTrainingAliases[14].original) == "CPU");
static_assert(kTrainingAliases[15].id == 239 && std::string_view(kTrainingAliases[15].original) == "CROUCH");
static_assert(kTrainingAliases[16].id == 240 && std::string_view(kTrainingAliases[16].original) == "Check");
static_assert(kTrainingAliases[17].id == 241 && std::string_view(kTrainingAliases[17].original) == "DODGE");
static_assert(kTrainingAliases[18].id == 242 && std::string_view(kTrainingAliases[18].original) == "DUMMY");
static_assert(kTrainingAliases[19].id == 243 && std::string_view(kTrainingAliases[19].original) == "DUMMY SETTING MENU");
static_assert(kTrainingAliases[20].id == 244 && std::string_view(kTrainingAliases[20].original) == "ENEMY SETTING MENU");
static_assert(kTrainingAliases[21].id == 245 && std::string_view(kTrainingAliases[21].original) == "FIRST HIT");
static_assert(kTrainingAliases[22].id == 246 && std::string_view(kTrainingAliases[22].original) == "FORWARD");
static_assert(kTrainingAliases[23].id == 247 && std::string_view(kTrainingAliases[23].original) == "HIGH COUNTER");
static_assert(kTrainingAliases[24].id == 248 && std::string_view(kTrainingAliases[24].original) == "Immediately MAX");
static_assert(kTrainingAliases[25].id == 249 && std::string_view(kTrainingAliases[25].original) == "JUMP");
static_assert(kTrainingAliases[26].id == 250 && std::string_view(kTrainingAliases[26].original) == "LOW COUNTER");
static_assert(kTrainingAliases[27].id == 251 && std::string_view(kTrainingAliases[27].original) == "MANUAL");
static_assert(kTrainingAliases[28].id == 252 && std::string_view(kTrainingAliases[28].original) == "MAX");
static_assert(kTrainingAliases[29].id == 253 && std::string_view(kTrainingAliases[29].original) == "NEUTRAL");
static_assert(kTrainingAliases[30].id == 254 && std::string_view(kTrainingAliases[30].original) == "NO RECOVER");
static_assert(kTrainingAliases[31].id == 255 && std::string_view(kTrainingAliases[31].original) == "NORMAL");
static_assert(kTrainingAliases[32].id == 256 && std::string_view(kTrainingAliases[32].original) == "OFF");
static_assert(kTrainingAliases[33].id == 257 && std::string_view(kTrainingAliases[33].original) == "ON");
static_assert(kTrainingAliases[34].id == 258 && std::string_view(kTrainingAliases[34].original) == "RANDOM");
static_assert(kTrainingAliases[35].id == 259 && std::string_view(kTrainingAliases[35].original) == "RANDOM HIGH");
static_assert(kTrainingAliases[36].id == 260 && std::string_view(kTrainingAliases[36].original) == "RANDOM LOW");
static_assert(kTrainingAliases[37].id == 261 && std::string_view(kTrainingAliases[37].original) == "RANDOM-FAST FRAME");
static_assert(kTrainingAliases[38].id == 262 && std::string_view(kTrainingAliases[38].original) == "RANDOM-LATE FRAME");
static_assert(kTrainingAliases[39].id == 263 && std::string_view(kTrainingAliases[39].original) == "RANDOM-RANDOM FRAME");
static_assert(kTrainingAliases[40].id == 264 && std::string_view(kTrainingAliases[40].original) == "RANDOM1");
static_assert(kTrainingAliases[41].id == 265 && std::string_view(kTrainingAliases[41].original) == "RANDOM2");
static_assert(kTrainingAliases[42].id == 266 && std::string_view(kTrainingAliases[42].original) == "RECOVER");
static_assert(kTrainingAliases[43].id == 267 && std::string_view(kTrainingAliases[43].original) == "RECOVER  25%");
static_assert(kTrainingAliases[44].id == 268 && std::string_view(kTrainingAliases[44].original) == "RECOVER  50%");
static_assert(kTrainingAliases[45].id == 269 && std::string_view(kTrainingAliases[45].original) == "RECOVER  75%");
static_assert(kTrainingAliases[46].id == 270 && std::string_view(kTrainingAliases[46].original) == "RECOVER 100%");
static_assert(kTrainingAliases[47].id == 271 && std::string_view(kTrainingAliases[47].original) == "RECOVER A");
static_assert(kTrainingAliases[48].id == 272 && std::string_view(kTrainingAliases[48].original) == "RECOVER B");
static_assert(kTrainingAliases[49].id == 273 && std::string_view(kTrainingAliases[49].original) == "RECOVER C");
static_assert(kTrainingAliases[50].id == 274 && std::string_view(kTrainingAliases[50].original) == "RECOVER D");
static_assert(kTrainingAliases[51].id == 275 && std::string_view(kTrainingAliases[51].original) == "SELECT SLOT");
static_assert(kTrainingAliases[52].id == 276 && std::string_view(kTrainingAliases[52].original) == "SLOT 01 ");
static_assert(kTrainingAliases[53].id == 277 && std::string_view(kTrainingAliases[53].original) == "SLOT 02 ");
static_assert(kTrainingAliases[54].id == 278 && std::string_view(kTrainingAliases[54].original) == "SLOT 03 ");
static_assert(kTrainingAliases[55].id == 279 && std::string_view(kTrainingAliases[55].original) == "SLOT 04 ");
static_assert(kTrainingAliases[56].id == 280 && std::string_view(kTrainingAliases[56].original) == "SLOT 05 ");
static_assert(kTrainingAliases[57].id == 281 && std::string_view(kTrainingAliases[57].original) == "SLOT 06 ");
static_assert(kTrainingAliases[58].id == 282 && std::string_view(kTrainingAliases[58].original) == "SLOT 07 ");
static_assert(kTrainingAliases[59].id == 283 && std::string_view(kTrainingAliases[59].original) == "SLOT 08 ");
static_assert(kTrainingAliases[60].id == 284 && std::string_view(kTrainingAliases[60].original) == "SLOT 09 ");
static_assert(kTrainingAliases[61].id == 285 && std::string_view(kTrainingAliases[61].original) == "SLOT 10 ");
static_assert(kTrainingAliases[62].id == 286 && std::string_view(kTrainingAliases[62].original) == "STAND");
static_assert(kTrainingAliases[63].id == 287 && std::string_view(kTrainingAliases[63].original) == "STATUS GUARD");
static_assert(kTrainingAliases[64].id == 288 && std::string_view(kTrainingAliases[64].original) == "STATUS SHIELD");
static_assert(kTrainingAliases[65].id == 289 && std::string_view(kTrainingAliases[65].original) == "TRAINING DISPLAY MENU");
static_assert(kTrainingAliases[66].id == 290 && std::string_view(kTrainingAliases[66].original) == "TRAINING MENU");
static_assert(kTrainingAliases[67].id == 291 && std::string_view(kTrainingAliases[67].original) == "UNLIMITED");
static_assert(kTrainingAliases[68].id == 292 && std::string_view(kTrainingAliases[68].original) == "WAIT");
inline constexpr MenuAliases aliases[7][3] = {
    {aliasesFor(AppLang::Jpn, MenuContext::Settings), aliasesFor(AppLang::Jpn, MenuContext::Binding), aliasesFor(AppLang::Jpn, MenuContext::Training)},
    {aliasesFor(AppLang::Eng, MenuContext::Settings), aliasesFor(AppLang::Eng, MenuContext::Binding), aliasesFor(AppLang::Eng, MenuContext::Training)},
    {aliasesFor(AppLang::Zh, MenuContext::Settings), aliasesFor(AppLang::Zh, MenuContext::Binding), aliasesFor(AppLang::Zh, MenuContext::Training)},
    {aliasesFor(AppLang::Kor, MenuContext::Settings), aliasesFor(AppLang::Kor, MenuContext::Binding), aliasesFor(AppLang::Kor, MenuContext::Training)},
    {aliasesFor(AppLang::Rus, MenuContext::Settings), aliasesFor(AppLang::Rus, MenuContext::Binding), aliasesFor(AppLang::Rus, MenuContext::Training)},
    {aliasesFor(AppLang::Fra, MenuContext::Settings), aliasesFor(AppLang::Fra, MenuContext::Binding), aliasesFor(AppLang::Fra, MenuContext::Training)},
    {aliasesFor(AppLang::Spa, MenuContext::Settings), aliasesFor(AppLang::Spa, MenuContext::Binding), aliasesFor(AppLang::Spa, MenuContext::Training)},
};
inline constexpr unsigned count = 382;
inline constexpr SpritePlacement sprites[7][count] = {
    { // jpn
        {}, // 0
        {}, // 1
        {}, // 2
        {}, // 3
        {}, // 4
        {}, // 5
        {}, // 6
        {}, // 7
        {}, // 8
        {}, // 9
        {}, // 10
        {}, // 11
        {}, // 12
        {}, // 13
        {}, // 14
        {}, // 15
        {}, // 16
        {}, // 17
        {}, // 18
        {}, // 19
        {}, // 20
        {}, // 21
        {}, // 22
        {}, // 23
        {}, // 24
        {}, // 25
        {}, // 26
        {}, // 27
        {}, // 28
        {}, // 29
        {}, // 30
        {}, // 31
        {}, // 32
        {}, // 33
        {}, // 34
        {}, // 35
        {}, // 36
        {}, // 37
        {}, // 38
        {}, // 39
        {}, // 40
        {}, // 41
        {}, // 42
        {}, // 43
        {}, // 44
        {}, // 45
        {}, // 46
        {}, // 47
        {}, // 48
        {}, // 49
        {}, // 50
        {}, // 51
        {}, // 52
        {}, // 53
        {}, // 54
        {}, // 55
        {}, // 56
        {}, // 57
        {}, // 58
        {}, // 59
        {}, // 60
        {}, // 61
        {}, // 62
        {}, // 63
        {}, // 64
        {}, // 65
        {}, // 66
        {}, // 67
        {}, // 68
        {}, // 69
        {}, // 70
        {}, // 71
        {}, // 72
        {}, // 73
        {}, // 74
        {}, // 75
        {}, // 76
        {}, // 77
        {}, // 78
        {}, // 79
        {}, // 80
        {}, // 81
        {}, // 82
        {}, // 83
        {}, // 84
        {}, // 85
        {}, // 86
        {}, // 87
        {}, // 88
        {}, // 89
        {}, // 90
        {}, // 91
        {}, // 92
        {}, // 93
        {}, // 94
        {}, // 95
        {}, // 96
        {}, // 97
        {}, // 98
        {}, // 99
        {}, // 100
        {}, // 101
        {}, // 102
        {}, // 103
        {}, // 104
        {}, // 105
        {}, // 106
        {}, // 107
        {}, // 108
        {}, // 109
        {}, // 110
        {}, // 111
        {}, // 112
        {}, // 113
        {}, // 114
        {}, // 115
        {}, // 116
        {}, // 117
        {}, // 118
        {}, // 119
        {}, // 120
        {}, // 121
        {}, // 122
        {}, // 123
        {}, // 124
        {}, // 125
        {}, // 126
        {}, // 127
        {}, // 128
        {}, // 129
        {}, // 130
        {}, // 131
        {}, // 132
        {}, // 133
        {}, // 134
        {}, // 135
        {}, // 136
        {}, // 137
        {0, 1890, 352, 156, 48, 0, 52}, // 138
        {}, // 139
        {}, // 140
        {}, // 141
        {}, // 142
        {}, // 143
        {}, // 144
        {}, // 145
        {}, // 146
        {}, // 147
        {}, // 148
        {}, // 149
        {}, // 150
        {}, // 151
        {}, // 152
        {}, // 153
        {}, // 154
        {}, // 155
        {}, // 156
        {}, // 157
        {}, // 158
        {}, // 159
        {}, // 160
        {0, 172, 452, 160, 16, 0, 134}, // 161
        {}, // 162
        {}, // 163
        {}, // 164
        {}, // 165
        {}, // 166
        {}, // 167
        {}, // 168
        {}, // 169
        {}, // 170
        {}, // 171
        {}, // 172
        {}, // 173
        {}, // 174
        {}, // 175
        {}, // 176
        {}, // 177
        {}, // 178
        {}, // 179
        {}, // 180
        {}, // 181
        {}, // 182
        {}, // 183
        {}, // 184
        {}, // 185
        {}, // 186
        {}, // 187
        {}, // 188
        {}, // 189
        {}, // 190
        {}, // 191
        {}, // 192
        {}, // 193
        {}, // 194
        {}, // 195
        {}, // 196
        {}, // 197
        {}, // 198
        {}, // 199
        {}, // 200
        {}, // 201
        {}, // 202
        {}, // 203
        {}, // 204
        {}, // 205
        {}, // 206
        {}, // 207
        {}, // 208
        {}, // 209
        {}, // 210
        {}, // 211
        {}, // 212
        {}, // 213
        {}, // 214
        {}, // 215
        {}, // 216
        {}, // 217
        {}, // 218
        {}, // 219
        {}, // 220
        {}, // 221
        {}, // 222
        {}, // 223
        {}, // 224
        {}, // 225
        {}, // 226
        {}, // 227
        {}, // 228
        {}, // 229
        {}, // 230
        {}, // 231
        {}, // 232
        {}, // 233
        {}, // 234
        {}, // 235
        {}, // 236
        {}, // 237
        {}, // 238
        {}, // 239
        {}, // 240
        {}, // 241
        {}, // 242
        {}, // 243
        {}, // 244
        {}, // 245
        {}, // 246
        {}, // 247
        {}, // 248
        {}, // 249
        {}, // 250
        {}, // 251
        {}, // 252
        {}, // 253
        {}, // 254
        {}, // 255
        {}, // 256
        {}, // 257
        {}, // 258
        {}, // 259
        {}, // 260
        {}, // 261
        {}, // 262
        {}, // 263
        {}, // 264
        {}, // 265
        {}, // 266
        {}, // 267
        {}, // 268
        {}, // 269
        {}, // 270
        {}, // 271
        {}, // 272
        {}, // 273
        {}, // 274
        {}, // 275
        {}, // 276
        {}, // 277
        {}, // 278
        {}, // 279
        {}, // 280
        {}, // 281
        {}, // 282
        {}, // 283
        {}, // 284
        {}, // 285
        {}, // 286
        {}, // 287
        {}, // 288
        {}, // 289
        {}, // 290
        {}, // 291
        {}, // 292
        {0, 1290, 452, 144, 16, 0, 131}, // 293
        {0, 1128, 2, 522, 48, 0, 174}, // 294
        {0, 924, 52, 432, 48, 0, 144}, // 295
        {0, 2, 52, 477, 48, 0, 159}, // 296
        {0, 762, 202, 354, 48, 0, 118}, // 297
        {0, 421, 152, 396, 48, 0, 132}, // 298
        {0, 1652, 2, 384, 48, 0, 128}, // 299
        {0, 2, 2, 588, 48, 0, 196}, // 300
        {0, 481, 52, 441, 48, 0, 147}, // 301
        {0, 1358, 52, 417, 48, 0, 139}, // 302
        {0, 2, 102, 417, 48, 0, 139}, // 303
        {0, 1366, 252, 300, 48, 0, 100}, // 304
        {0, 819, 152, 378, 48, 0, 126}, // 305
        {0, 1118, 202, 339, 48, 0, 113}, // 306
        {0, 1459, 202, 339, 48, 0, 113}, // 307
        {0, 1668, 252, 300, 48, 0, 100}, // 308
        {0, 592, 2, 534, 48, 0, 178}, // 309
        {0, 421, 102, 417, 48, 0, 139}, // 310
        {0, 1678, 102, 360, 48, 0, 120}, // 311
        {0, 1777, 52, 256, 16, 0, 188}, // 312
        {0, 840, 102, 417, 48, 0, 139}, // 313
        {0, 1259, 102, 417, 48, 0, 139}, // 314
        {0, 1199, 152, 378, 48, 0, 126}, // 315
        {0, 2, 252, 339, 48, 0, 113}, // 316
        {0, 343, 252, 339, 48, 0, 113}, // 317
        {0, 2, 152, 417, 48, 0, 139}, // 318
        {0, 684, 252, 339, 48, 0, 113}, // 319
        {0, 1025, 252, 339, 48, 0, 113}, // 320
        {0, 1579, 152, 378, 48, 0, 126}, // 321
        {0, 1800, 202, 246, 48, 0, 82}, // 322
        {0, 2, 202, 378, 48, 0, 126}, // 323
        {0, 382, 202, 378, 48, 0, 126}, // 324
        {0, 1502, 352, 192, 16, 0, 162}, // 325
        {0, 454, 352, 208, 16, 0, 170}, // 326
        {0, 1246, 302, 224, 16, 0, 193}, // 327
        {0, 1436, 452, 144, 16, 0, 125}, // 328
        {0, 654, 502, 112, 16, 0, 94}, // 329
        {0, 768, 502, 112, 16, 0, 107}, // 330
        {0, 1110, 502, 96, 16, 0, 91}, // 331
        {0, 264, 502, 128, 16, 0, 124}, // 332
        {0, 778, 402, 176, 16, 0, 156}, // 333
        {0, 394, 502, 128, 16, 0, 117}, // 334
        {0, 524, 502, 128, 16, 0, 119}, // 335
        {0, 956, 402, 176, 16, 0, 132}, // 336
        {0, 1472, 302, 224, 16, 0, 196}, // 337
        {0, 334, 452, 160, 16, 0, 139}, // 338
        {0, 654, 502, 112, 16, 0, 94}, // 339
        {0, 1134, 402, 176, 16, 0, 155}, // 340
        {0, 1312, 402, 176, 16, 0, 147}, // 341
        {0, 1696, 352, 192, 16, 0, 139}, // 342
        {0, 264, 502, 128, 16, 0, 124}, // 343
        {0, 664, 352, 208, 16, 0, 166}, // 344
        {0, 2, 302, 256, 16, 0, 199}, // 345
        {0, 778, 402, 176, 16, 0, 156}, // 346
        {0, 496, 452, 160, 16, 0, 140}, // 347
        {0, 2, 402, 192, 16, 0, 161}, // 348
        {0, 1959, 152, 64, 16, 0, 55}, // 349
        {0, 1004, 302, 240, 16, 0, 210}, // 350
        {0, 1208, 502, 96, 16, 0, 77}, // 351
        {0, 1924, 302, 113, 48, 0, 38}, // 352
        {0, 979, 452, 156, 48, 0, 52}, // 353
        {0, 1490, 402, 176, 16, 0, 146}, // 354
        {0, 260, 302, 246, 48, 0, 82}, // 355
        {0, 508, 302, 246, 48, 0, 82}, // 356
        {0, 1874, 452, 129, 48, 0, 43}, // 357
        {0, 756, 302, 246, 48, 0, 82}, // 358
        {0, 2, 502, 129, 48, 0, 43}, // 359
        {0, 1668, 402, 168, 48, 0, 56}, // 360
        {0, 1306, 502, 90, 48, 0, 30}, // 361
        {0, 1398, 502, 90, 48, 0, 30}, // 362
        {0, 1838, 402, 168, 48, 0, 56}, // 363
        {0, 133, 502, 129, 48, 0, 43}, // 364
        {0, 1084, 352, 207, 48, 0, 69}, // 365
        {0, 2, 452, 168, 48, 0, 56}, // 366
        {0, 1293, 352, 207, 48, 0, 69}, // 367
        {0, 658, 452, 160, 16, 0, 144}, // 368
        {0, 882, 502, 112, 16, 0, 91}, // 369
        {0, 1698, 302, 224, 16, 0, 191}, // 370
        {0, 2, 352, 224, 16, 0, 190}, // 371
        {0, 996, 502, 112, 16, 0, 91}, // 372
        {0, 196, 402, 192, 16, 0, 160}, // 373
        {0, 1582, 452, 144, 16, 0, 127}, // 374
        {0, 874, 352, 208, 16, 0, 170}, // 375
        {0, 390, 402, 192, 16, 0, 169}, // 376
        {0, 1728, 452, 144, 16, 0, 119}, // 377
        {0, 228, 352, 224, 16, 0, 194}, // 378
        {0, 584, 402, 192, 16, 0, 161}, // 379
        {0, 820, 452, 157, 48, 0, 52}, // 380
        {0, 1137, 452, 151, 48, 0, 50}, // 381
    },
    { // eng
        {}, // 0
        {}, // 1
        {}, // 2
        {}, // 3
        {}, // 4
        {}, // 5
        {}, // 6
        {}, // 7
        {}, // 8
        {}, // 9
        {}, // 10
        {}, // 11
        {}, // 12
        {}, // 13
        {}, // 14
        {}, // 15
        {}, // 16
        {}, // 17
        {}, // 18
        {}, // 19
        {}, // 20
        {}, // 21
        {}, // 22
        {}, // 23
        {}, // 24
        {}, // 25
        {}, // 26
        {}, // 27
        {}, // 28
        {}, // 29
        {}, // 30
        {}, // 31
        {}, // 32
        {}, // 33
        {}, // 34
        {}, // 35
        {}, // 36
        {}, // 37
        {}, // 38
        {}, // 39
        {}, // 40
        {}, // 41
        {}, // 42
        {}, // 43
        {}, // 44
        {}, // 45
        {}, // 46
        {}, // 47
        {}, // 48
        {}, // 49
        {}, // 50
        {}, // 51
        {}, // 52
        {}, // 53
        {}, // 54
        {}, // 55
        {}, // 56
        {}, // 57
        {}, // 58
        {}, // 59
        {}, // 60
        {}, // 61
        {}, // 62
        {}, // 63
        {}, // 64
        {}, // 65
        {}, // 66
        {}, // 67
        {}, // 68
        {}, // 69
        {}, // 70
        {}, // 71
        {}, // 72
        {}, // 73
        {}, // 74
        {}, // 75
        {}, // 76
        {}, // 77
        {}, // 78
        {}, // 79
        {}, // 80
        {}, // 81
        {}, // 82
        {}, // 83
        {}, // 84
        {}, // 85
        {}, // 86
        {}, // 87
        {}, // 88
        {}, // 89
        {}, // 90
        {}, // 91
        {}, // 92
        {}, // 93
        {}, // 94
        {}, // 95
        {}, // 96
        {}, // 97
        {}, // 98
        {}, // 99
        {}, // 100
        {}, // 101
        {}, // 102
        {}, // 103
        {}, // 104
        {}, // 105
        {}, // 106
        {}, // 107
        {}, // 108
        {}, // 109
        {}, // 110
        {}, // 111
        {}, // 112
        {}, // 113
        {}, // 114
        {}, // 115
        {}, // 116
        {}, // 117
        {}, // 118
        {}, // 119
        {}, // 120
        {}, // 121
        {}, // 122
        {}, // 123
        {}, // 124
        {}, // 125
        {}, // 126
        {}, // 127
        {}, // 128
        {}, // 129
        {}, // 130
        {}, // 131
        {}, // 132
        {}, // 133
        {}, // 134
        {}, // 135
        {}, // 136
        {}, // 137
        {0, 164, 402, 156, 48, 0, 52}, // 138
        {}, // 139
        {}, // 140
        {}, // 141
        {}, // 142
        {}, // 143
        {}, // 144
        {}, // 145
        {}, // 146
        {}, // 147
        {}, // 148
        {}, // 149
        {}, // 150
        {}, // 151
        {}, // 152
        {}, // 153
        {}, // 154
        {}, // 155
        {}, // 156
        {}, // 157
        {}, // 158
        {}, // 159
        {}, // 160
        {0, 892, 352, 160, 16, 0, 134}, // 161
        {}, // 162
        {}, // 163
        {}, // 164
        {}, // 165
        {}, // 166
        {}, // 167
        {}, // 168
        {}, // 169
        {}, // 170
        {}, // 171
        {}, // 172
        {}, // 173
        {}, // 174
        {}, // 175
        {}, // 176
        {}, // 177
        {}, // 178
        {}, // 179
        {}, // 180
        {}, // 181
        {}, // 182
        {}, // 183
        {}, // 184
        {}, // 185
        {}, // 186
        {}, // 187
        {}, // 188
        {}, // 189
        {}, // 190
        {}, // 191
        {}, // 192
        {}, // 193
        {}, // 194
        {}, // 195
        {}, // 196
        {}, // 197
        {}, // 198
        {}, // 199
        {}, // 200
        {}, // 201
        {}, // 202
        {}, // 203
        {}, // 204
        {}, // 205
        {}, // 206
        {}, // 207
        {}, // 208
        {}, // 209
        {}, // 210
        {}, // 211
        {}, // 212
        {}, // 213
        {}, // 214
        {}, // 215
        {}, // 216
        {}, // 217
        {}, // 218
        {}, // 219
        {}, // 220
        {}, // 221
        {}, // 222
        {}, // 223
        {}, // 224
        {}, // 225
        {}, // 226
        {}, // 227
        {}, // 228
        {}, // 229
        {}, // 230
        {}, // 231
        {}, // 232
        {}, // 233
        {}, // 234
        {}, // 235
        {}, // 236
        {}, // 237
        {}, // 238
        {}, // 239
        {}, // 240
        {}, // 241
        {}, // 242
        {}, // 243
        {}, // 244
        {}, // 245
        {}, // 246
        {}, // 247
        {}, // 248
        {}, // 249
        {}, // 250
        {}, // 251
        {}, // 252
        {}, // 253
        {}, // 254
        {}, // 255
        {}, // 256
        {}, // 257
        {}, // 258
        {}, // 259
        {}, // 260
        {}, // 261
        {}, // 262
        {}, // 263
        {}, // 264
        {}, // 265
        {}, // 266
        {}, // 267
        {}, // 268
        {}, // 269
        {}, // 270
        {}, // 271
        {}, // 272
        {}, // 273
        {}, // 274
        {}, // 275
        {}, // 276
        {}, // 277
        {}, // 278
        {}, // 279
        {}, // 280
        {}, // 281
        {}, // 282
        {}, // 283
        {}, // 284
        {}, // 285
        {}, // 286
        {}, // 287
        {}, // 288
        {}, // 289
        {}, // 290
        {}, // 291
        {}, // 292
        {0, 633, 402, 144, 16, 0, 131}, // 293
        {0, 1404, 202, 240, 16, 0, 211}, // 294
        {0, 212, 302, 192, 16, 0, 160}, // 295
        {0, 1148, 252, 208, 16, 0, 174}, // 296
        {0, 1054, 352, 160, 16, 0, 153}, // 297
        {0, 1216, 352, 160, 16, 0, 148}, // 298
        {0, 1358, 252, 208, 16, 0, 197}, // 299
        {0, 1408, 102, 345, 16, 0, 320}, // 300
        {0, 2, 152, 336, 16, 0, 243}, // 301
        {0, 1602, 2, 368, 16, 0, 289}, // 302
        {0, 2, 52, 368, 16, 0, 287}, // 303
        {0, 2, 2, 416, 16, 0, 292}, // 304
        {0, 340, 152, 336, 16, 0, 240}, // 305
        {0, 1112, 52, 352, 16, 0, 264}, // 306
        {0, 324, 202, 304, 16, 0, 219}, // 307
        {0, 678, 152, 336, 16, 0, 263}, // 308
        {0, 1353, 152, 334, 16, 0, 320}, // 309
        {0, 2, 202, 320, 16, 0, 243}, // 310
        {0, 1755, 102, 272, 16, 0, 190}, // 311
        {0, 630, 202, 256, 16, 0, 188}, // 312
        {0, 372, 52, 368, 16, 0, 273}, // 313
        {0, 742, 52, 368, 16, 0, 276}, // 314
        {0, 1016, 152, 335, 16, 0, 320}, // 315
        {0, 420, 2, 400, 16, 0, 307}, // 316
        {0, 1215, 2, 385, 16, 0, 320}, // 317
        {0, 822, 2, 391, 16, 0, 320}, // 318
        {0, 1689, 152, 324, 16, 0, 320}, // 319
        {0, 1466, 52, 352, 16, 0, 274}, // 320
        {0, 2, 102, 352, 16, 0, 261}, // 321
        {0, 356, 102, 352, 16, 0, 243}, // 322
        {0, 1060, 102, 346, 16, 0, 320}, // 323
        {0, 710, 102, 348, 16, 0, 320}, // 324
        {0, 406, 302, 192, 16, 0, 162}, // 325
        {0, 1568, 252, 208, 16, 0, 170}, // 326
        {0, 1820, 52, 224, 16, 0, 193}, // 327
        {0, 779, 402, 144, 16, 0, 125}, // 328
        {0, 1867, 402, 112, 16, 0, 94}, // 329
        {0, 2, 452, 112, 16, 0, 107}, // 330
        {0, 458, 452, 96, 16, 0, 91}, // 331
        {0, 1217, 402, 128, 16, 0, 124}, // 332
        {0, 1570, 302, 176, 16, 0, 156}, // 333
        {0, 1347, 402, 128, 16, 0, 117}, // 334
        {0, 1477, 402, 128, 16, 0, 119}, // 335
        {0, 1748, 302, 176, 16, 0, 132}, // 336
        {0, 244, 252, 224, 16, 0, 196}, // 337
        {0, 1378, 352, 160, 16, 0, 139}, // 338
        {0, 1867, 402, 112, 16, 0, 94}, // 339
        {0, 2, 352, 176, 16, 0, 155}, // 340
        {0, 180, 352, 176, 16, 0, 147}, // 341
        {0, 600, 302, 192, 16, 0, 139}, // 342
        {0, 1217, 402, 128, 16, 0, 124}, // 343
        {0, 1778, 252, 208, 16, 0, 166}, // 344
        {0, 888, 202, 256, 16, 0, 199}, // 345
        {0, 1570, 302, 176, 16, 0, 156}, // 346
        {0, 1540, 352, 160, 16, 0, 140}, // 347
        {0, 794, 302, 192, 16, 0, 161}, // 348
        {0, 1972, 2, 64, 16, 0, 55}, // 349
        {0, 1646, 202, 240, 16, 0, 210}, // 350
        {0, 556, 452, 96, 16, 0, 77}, // 351
        {0, 1926, 302, 113, 48, 0, 38}, // 352
        {0, 322, 402, 156, 48, 0, 52}, // 353
        {0, 358, 352, 176, 16, 0, 146}, // 354
        {0, 988, 302, 192, 16, 0, 135}, // 355
        {0, 1146, 202, 256, 16, 0, 171}, // 356
        {0, 1607, 402, 128, 16, 0, 92}, // 357
        {0, 116, 452, 112, 16, 0, 74}, // 358
        {0, 1981, 402, 64, 16, 0, 42}, // 359
        {0, 1702, 352, 160, 16, 0, 119}, // 360
        {0, 752, 452, 80, 16, 0, 51}, // 361
        {0, 654, 452, 96, 16, 0, 70}, // 362
        {0, 536, 352, 176, 16, 0, 126}, // 363
        {0, 834, 452, 64, 16, 0, 44}, // 364
        {0, 2, 252, 240, 16, 0, 164}, // 365
        {0, 1864, 352, 160, 16, 0, 121}, // 366
        {0, 1737, 402, 128, 16, 0, 87}, // 367
        {0, 2, 402, 160, 16, 0, 144}, // 368
        {0, 230, 452, 112, 16, 0, 91}, // 369
        {0, 470, 252, 224, 16, 0, 191}, // 370
        {0, 696, 252, 224, 16, 0, 190}, // 371
        {0, 344, 452, 112, 16, 0, 91}, // 372
        {0, 714, 352, 176, 16, 0, 154}, // 373
        {0, 925, 402, 144, 16, 0, 127}, // 374
        {0, 2, 302, 208, 16, 0, 170}, // 375
        {0, 1182, 302, 192, 16, 0, 169}, // 376
        {0, 1071, 402, 144, 16, 0, 119}, // 377
        {0, 922, 252, 224, 16, 0, 194}, // 378
        {0, 1376, 302, 192, 16, 0, 161}, // 379
        {0, 1888, 202, 157, 48, 0, 52}, // 380
        {0, 480, 402, 151, 48, 0, 50}, // 381
    },
    { // zh
        {0, 156, 952, 151, 48, 0, 50}, // 0
        {0, 88, 1202, 83, 48, 0, 28}, // 1
        {0, 156, 952, 151, 48, 0, 50}, // 2
        {0, 88, 1202, 83, 48, 0, 28}, // 3
        {0, 160, 802, 155, 48, 0, 52}, // 4
        {0, 177, 552, 158, 48, 0, 53}, // 5
        {0, 337, 552, 158, 48, 0, 53}, // 6
        {0, 479, 652, 156, 48, 0, 52}, // 7
        {0, 2, 502, 193, 48, 0, 64}, // 8
        {0, 317, 802, 155, 48, 0, 52}, // 9
        {0, 637, 652, 156, 48, 0, 52}, // 10
        {0, 795, 652, 156, 48, 0, 52}, // 11
        {0, 953, 652, 156, 48, 0, 52}, // 12
        {0, 1111, 652, 156, 48, 0, 52}, // 13
        {0, 2, 502, 193, 48, 0, 64}, // 14
        {0, 317, 802, 155, 48, 0, 52}, // 15
        {0, 795, 652, 156, 48, 0, 52}, // 16
        {0, 1269, 652, 156, 48, 0, 52}, // 17
        {0, 1457, 552, 157, 48, 0, 52}, // 18
        {0, 474, 802, 155, 48, 0, 52}, // 19
        {0, 468, 302, 230, 48, 0, 77}, // 20
        {0, 1616, 552, 157, 48, 0, 52}, // 21
        {0, 647, 1102, 120, 48, 0, 40}, // 22
        {0, 1172, 502, 192, 48, 0, 64}, // 23
        {0, 1775, 552, 157, 48, 0, 52}, // 24
        {0, 1427, 652, 156, 48, 0, 52}, // 25
        {0, 631, 802, 155, 48, 0, 52}, // 26
        {0, 1845, 1152, 84, 48, 0, 28}, // 27
        {0, 1501, 1102, 119, 48, 0, 40}, // 28
        {0, 1585, 652, 156, 48, 0, 52}, // 29
        {0, 497, 552, 158, 48, 0, 53}, // 30
        {0, 1743, 652, 156, 48, 0, 52}, // 31
        {0, 2, 702, 156, 48, 0, 52}, // 32
        {0, 2, 602, 157, 48, 0, 52}, // 33
        {0, 158, 902, 153, 48, 0, 51}, // 34
        {0, 160, 702, 156, 48, 0, 52}, // 35
        {0, 88, 1202, 83, 48, 0, 28}, // 36
        {0, 364, 1152, 117, 48, 0, 39}, // 37
        {0, 1931, 1152, 84, 48, 0, 28}, // 38
        {0, 1236, 1252, 79, 48, 0, 26}, // 39
        {0, 1560, 1252, 78, 48, 0, 26}, // 40
        {0, 1317, 1252, 79, 48, 0, 26}, // 41
        {0, 513, 1202, 82, 48, 0, 27}, // 42
        {0, 597, 1202, 82, 48, 0, 27}, // 43
        {0, 788, 802, 155, 48, 0, 52}, // 44
        {0, 681, 1202, 82, 48, 0, 27}, // 45
        {0, 94, 1302, 43, 48, 0, 14}, // 46
        {0, 1959, 1252, 44, 48, 0, 15}, // 47
        {0, 765, 1202, 82, 48, 0, 27}, // 48
        {0, 543, 152, 267, 48, 0, 89}, // 49
        {0, 1771, 102, 269, 48, 0, 90}, // 50
        {0, 317, 802, 155, 48, 0, 52}, // 51
        {0, 1521, 1202, 81, 48, 0, 27}, // 52
        {0, 313, 902, 153, 48, 0, 51}, // 53
        {0, 334, 1252, 80, 48, 0, 27}, // 54
        {0, 1560, 502, 190, 48, 0, 63}, // 55
        {0, 334, 1252, 80, 48, 0, 27}, // 56
        {0, 161, 602, 157, 48, 0, 52}, // 57
        {0, 318, 702, 156, 48, 0, 52}, // 58
        {0, 476, 702, 156, 48, 0, 52}, // 59
        {0, 416, 1252, 80, 48, 0, 27}, // 60
        {0, 1640, 1252, 78, 48, 0, 26}, // 61
        {0, 320, 602, 157, 48, 0, 52}, // 62
        {0, 1604, 1202, 81, 48, 0, 27}, // 63
        {0, 634, 702, 156, 48, 0, 52}, // 64
        {0, 479, 602, 157, 48, 0, 52}, // 65
        {}, // 66
        {}, // 67
        {0, 787, 852, 154, 48, 0, 51}, // 68
        {0, 943, 852, 154, 48, 0, 51}, // 69
        {0, 1622, 1102, 119, 48, 0, 40}, // 70
        {0, 638, 602, 157, 48, 0, 52}, // 71
        {0, 1720, 1252, 78, 48, 0, 26}, // 72
        {0, 1099, 852, 154, 48, 0, 51}, // 73
        {0, 981, 252, 231, 48, 0, 77}, // 74
        {0, 156, 952, 151, 48, 0, 50}, // 75
        {0, 88, 1202, 83, 48, 0, 28}, // 76
        {0, 849, 1202, 82, 48, 0, 27}, // 77
        {0, 483, 1152, 117, 48, 0, 39}, // 78
        {0, 797, 602, 157, 48, 0, 52}, // 79
        {0, 787, 852, 154, 48, 0, 51}, // 80
        {0, 943, 852, 154, 48, 0, 51}, // 81
        {0, 1847, 352, 194, 48, 0, 65}, // 82
        {0, 1398, 902, 152, 48, 0, 51}, // 83
        {0, 792, 702, 156, 48, 0, 52}, // 84
        {0, 1214, 252, 231, 48, 0, 77}, // 85
        {0, 950, 702, 156, 48, 0, 52}, // 86
        {0, 1366, 502, 192, 48, 0, 64}, // 87
        {0, 700, 302, 230, 48, 0, 77}, // 88
        {0, 1255, 852, 154, 48, 0, 51}, // 89
        {0, 945, 802, 155, 48, 0, 52}, // 90
        {0, 156, 952, 151, 48, 0, 50}, // 91
        {0, 88, 1202, 83, 48, 0, 28}, // 92
        {0, 657, 552, 158, 48, 0, 53}, // 93
        {0, 817, 552, 158, 48, 0, 53}, // 94
        {0, 1102, 802, 155, 48, 0, 52}, // 95
        {0, 1259, 802, 155, 48, 0, 52}, // 96
        {0, 1416, 802, 155, 48, 0, 52}, // 97
        {0, 498, 1252, 80, 48, 0, 27}, // 98
        {0, 1411, 852, 154, 48, 0, 51}, // 99
        {0, 156, 952, 151, 48, 0, 50}, // 100
        {0, 88, 1202, 83, 48, 0, 28}, // 101
        {0, 1108, 702, 156, 48, 0, 52}, // 102
        {0, 956, 602, 157, 48, 0, 52}, // 103
        {0, 1266, 702, 156, 48, 0, 52}, // 104
        {0, 1157, 352, 228, 48, 0, 76}, // 105
        {0, 1387, 352, 228, 48, 0, 76}, // 106
        {0, 513, 252, 232, 48, 0, 77}, // 107
        {0, 1617, 352, 228, 48, 0, 76}, // 108
        {0, 483, 1152, 117, 48, 0, 39}, // 109
        {0, 787, 852, 154, 48, 0, 51}, // 110
        {0, 943, 852, 154, 48, 0, 51}, // 111
        {0, 797, 602, 157, 48, 0, 52}, // 112
        {0, 950, 702, 156, 48, 0, 52}, // 113
        {0, 1366, 502, 192, 48, 0, 64}, // 114
        {0, 1628, 302, 229, 48, 0, 76}, // 115
        {0, 977, 552, 158, 48, 0, 53}, // 116
        {0, 1115, 602, 157, 48, 0, 52}, // 117
        {0, 849, 1202, 82, 48, 0, 27}, // 118
        {0, 1398, 1252, 79, 48, 0, 26}, // 119
        {0, 1274, 602, 157, 48, 0, 52}, // 120
        {0, 769, 1102, 120, 48, 0, 40}, // 121
        {0, 1433, 602, 157, 48, 0, 52}, // 122
        {0, 1567, 852, 154, 48, 0, 51}, // 123
        {0, 1573, 802, 155, 48, 0, 52}, // 124
        {0, 156, 952, 151, 48, 0, 50}, // 125
        {0, 88, 1202, 83, 48, 0, 28}, // 126
        {0, 1424, 702, 156, 48, 0, 52}, // 127
        {0, 1730, 802, 155, 48, 0, 52}, // 128
        {0, 156, 952, 151, 48, 0, 50}, // 129
        {0, 88, 1202, 83, 48, 0, 28}, // 130
        {0, 1582, 702, 156, 48, 0, 52}, // 131
        {0, 950, 702, 156, 48, 0, 52}, // 132
        {0, 468, 902, 153, 48, 0, 51}, // 133
        {0, 1366, 502, 192, 48, 0, 64}, // 134
        {0, 2, 1302, 44, 48, 0, 15}, // 135
        {0, 139, 1302, 43, 48, 0, 14}, // 136
        {0, 580, 1252, 80, 48, 0, 27}, // 137
        {0, 1740, 702, 156, 48, 0, 52}, // 138
        {0, 891, 1102, 120, 48, 0, 40}, // 139
        {0, 662, 1252, 80, 48, 0, 27}, // 140
        {0, 2, 452, 209, 48, 0, 70}, // 141
        {0, 213, 452, 209, 48, 0, 70}, // 142
        {0, 1127, 402, 210, 48, 0, 70}, // 143
        {0, 1339, 402, 210, 48, 0, 70}, // 144
        {0, 1831, 202, 211, 48, 0, 70}, // 145
        {0, 914, 402, 211, 48, 0, 70}, // 146
        {0, 1551, 402, 210, 48, 0, 70}, // 147
        {0, 1763, 402, 210, 48, 0, 70}, // 148
        {0, 1013, 1102, 120, 48, 0, 40}, // 149
        {0, 1934, 552, 112, 48, 0, 37}, // 150
        {0, 1743, 1102, 119, 48, 0, 40}, // 151
        {0, 953, 1152, 110, 48, 0, 37}, // 152
        {0, 1135, 1102, 120, 48, 0, 40}, // 153
        {0, 1935, 1002, 111, 48, 0, 37}, // 154
        {0, 1276, 1152, 98, 48, 0, 33}, // 155
        {0, 1664, 1152, 89, 48, 0, 30}, // 156
        {0, 1474, 1152, 93, 48, 0, 31}, // 157
        {0, 2, 1202, 84, 48, 0, 28}, // 158
        {0, 1376, 1152, 96, 48, 0, 32}, // 159
        {0, 1755, 1152, 88, 48, 0, 29}, // 160
        {0, 197, 502, 193, 48, 0, 64}, // 161
        {0, 136, 1102, 130, 48, 0, 43}, // 162
        {0, 1510, 1052, 132, 48, 0, 44}, // 163
        {0, 1913, 252, 133, 48, 0, 44}, // 164
        {0, 835, 1052, 133, 48, 0, 44}, // 165
        {0, 970, 1052, 133, 48, 0, 44}, // 166
        {0, 427, 1052, 134, 48, 0, 45}, // 167
        {0, 2005, 1252, 41, 48, 0, 14}, // 168
        {0, 173, 1202, 83, 48, 0, 28}, // 169
        {0, 229, 1302, 42, 48, 0, 14}, // 170
        {0, 1687, 1202, 81, 48, 0, 27}, // 171
        {0, 258, 1202, 83, 48, 0, 28}, // 172
        {0, 1770, 1202, 81, 48, 0, 27}, // 173
        {0, 1984, 952, 45, 48, 0, 15}, // 174
        {0, 1853, 1202, 81, 48, 0, 27}, // 175
        {0, 1065, 1152, 105, 48, 0, 35}, // 176
        {0, 400, 1102, 122, 48, 0, 41}, // 177
        {0, 1792, 1002, 141, 48, 0, 47}, // 178
        {0, 933, 1202, 82, 48, 0, 27}, // 179
        {0, 1352, 1002, 146, 48, 0, 49}, // 180
        {0, 1898, 702, 148, 48, 0, 49}, // 181
        {0, 286, 1052, 139, 48, 0, 46}, // 182
        {0, 1910, 602, 135, 48, 0, 45}, // 183
        {0, 1647, 1002, 143, 48, 0, 48}, // 184
        {0, 1898, 752, 148, 48, 0, 49}, // 185
        {0, 1901, 652, 145, 48, 0, 48}, // 186
        {0, 1054, 1002, 147, 48, 0, 49}, // 187
        {0, 304, 1002, 148, 48, 0, 49}, // 188
        {0, 454, 1002, 148, 48, 0, 49}, // 189
        {0, 604, 1002, 148, 48, 0, 49}, // 190
        {0, 1682, 952, 149, 48, 0, 50}, // 191
        {0, 1074, 952, 150, 48, 0, 50}, // 192
        {0, 754, 1002, 148, 48, 0, 49}, // 193
        {0, 904, 1002, 148, 48, 0, 49}, // 194
        {0, 392, 502, 193, 48, 0, 64}, // 195
        {0, 184, 1302, 43, 48, 0, 14}, // 196
        {0, 1985, 1102, 45, 48, 0, 15}, // 197
        {0, 1845, 1152, 84, 48, 0, 28}, // 198
        {0, 309, 952, 151, 48, 0, 50}, // 199
        {0, 1887, 802, 155, 48, 0, 52}, // 200
        {0, 1723, 852, 154, 48, 0, 51}, // 201
        {0, 1879, 852, 154, 48, 0, 51}, // 202
        {0, 48, 1302, 44, 48, 0, 15}, // 203
        {0, 1942, 502, 104, 48, 0, 35}, // 204
        {0, 524, 1102, 121, 48, 0, 40}, // 205
        {0, 2, 1052, 140, 48, 0, 47}, // 206
        {0, 273, 1302, 42, 48, 0, 14}, // 207
        {0, 1172, 1152, 102, 48, 0, 34}, // 208
        {0, 1569, 1152, 93, 48, 0, 31}, // 209
        {0, 744, 1252, 80, 48, 0, 27}, // 210
        {0, 317, 1302, 42, 48, 0, 14}, // 211
        {0, 1552, 902, 152, 48, 0, 51}, // 212
        {0, 1811, 52, 235, 48, 0, 78}, // 213
        {0, 1226, 952, 150, 48, 0, 50}, // 214
        {0, 1833, 952, 149, 48, 0, 50}, // 215
        {0, 721, 1152, 115, 48, 0, 38}, // 216
        {0, 1936, 1202, 81, 48, 0, 27}, // 217
        {0, 1500, 1002, 145, 48, 0, 48}, // 218
        {0, 1203, 1002, 147, 48, 0, 49}, // 219
        {0, 826, 1252, 80, 48, 0, 27}, // 220
        {0, 2, 752, 156, 48, 0, 52}, // 221
        {0, 908, 1252, 80, 48, 0, 27}, // 222
        {0, 1800, 1252, 78, 48, 0, 26}, // 223
        {0, 1975, 402, 71, 48, 0, 24}, // 224
        {0, 2, 852, 155, 48, 0, 52}, // 225
        {0, 1706, 902, 152, 48, 0, 51}, // 226
        {0, 462, 952, 151, 48, 0, 50}, // 227
        {0, 623, 902, 153, 48, 0, 51}, // 228
        {0, 1017, 1202, 82, 48, 0, 27}, // 229
        {0, 1257, 1102, 120, 48, 0, 40}, // 230
        {0, 1864, 1102, 119, 48, 0, 40}, // 231
        {0, 160, 752, 156, 48, 0, 52}, // 232
        {0, 318, 752, 156, 48, 0, 52}, // 233
        {0, 2, 352, 229, 48, 0, 76}, // 234
        {0, 2, 1252, 81, 48, 0, 27}, // 235
        {0, 1108, 702, 156, 48, 0, 52}, // 236
        {0, 1379, 1102, 120, 48, 0, 40}, // 237
        {0, 2, 902, 154, 48, 0, 51}, // 238
        {0, 343, 1202, 83, 48, 0, 28}, // 239
        {0, 1880, 1252, 77, 48, 0, 26}, // 240
        {0, 1101, 1202, 82, 48, 0, 27}, // 241
        {0, 615, 952, 151, 48, 0, 50}, // 242
        {0, 1157, 352, 228, 48, 0, 76}, // 243
        {0, 1266, 702, 156, 48, 0, 52}, // 244
        {0, 778, 902, 153, 48, 0, 51}, // 245
        {0, 85, 1252, 81, 48, 0, 27}, // 246
        {0, 244, 1152, 118, 48, 0, 39}, // 247
        {0, 1253, 452, 194, 48, 0, 65}, // 248
        {0, 1185, 1202, 82, 48, 0, 27}, // 249
        {0, 2, 1152, 119, 48, 0, 40}, // 250
        {0, 476, 752, 156, 48, 0, 52}, // 251
        {0, 1449, 452, 194, 48, 0, 65}, // 252
        {0, 1269, 1202, 82, 48, 0, 27}, // 253
        {0, 602, 1152, 117, 48, 0, 39}, // 254
        {0, 1317, 1252, 79, 48, 0, 26}, // 255
        {0, 184, 1302, 43, 48, 0, 14}, // 256
        {0, 1985, 1102, 45, 48, 0, 15}, // 257
        {0, 990, 1252, 80, 48, 0, 27}, // 258
        {0, 587, 502, 193, 48, 0, 64}, // 259
        {0, 782, 502, 193, 48, 0, 64}, // 260
        {0, 233, 352, 229, 48, 0, 76}, // 261
        {0, 464, 352, 229, 48, 0, 76}, // 262
        {0, 812, 152, 266, 48, 0, 89}, // 263
        {0, 159, 852, 155, 48, 0, 52}, // 264
        {0, 695, 352, 229, 48, 0, 76}, // 265
        {0, 2, 402, 228, 48, 0, 76}, // 266
        {0, 635, 452, 204, 48, 0, 68}, // 267
        {0, 841, 452, 204, 48, 0, 68}, // 268
        {0, 1047, 452, 204, 48, 0, 68}, // 269
        {0, 232, 402, 226, 48, 0, 75}, // 270
        {0, 1860, 902, 152, 48, 0, 51}, // 271
        {0, 1378, 952, 150, 48, 0, 50}, // 272
        {0, 2, 1002, 149, 48, 0, 50}, // 273
        {0, 768, 952, 151, 48, 0, 50}, // 274
        {0, 316, 852, 155, 48, 0, 52}, // 275
        {0, 268, 1102, 130, 48, 0, 43}, // 276
        {0, 1644, 1052, 132, 48, 0, 44}, // 277
        {0, 1778, 1052, 132, 48, 0, 44}, // 278
        {0, 1912, 1052, 132, 48, 0, 44}, // 279
        {0, 1105, 1052, 133, 48, 0, 44}, // 280
        {0, 563, 1052, 134, 48, 0, 45}, // 281
        {0, 699, 1052, 134, 48, 0, 45}, // 282
        {0, 2, 1102, 132, 48, 0, 44}, // 283
        {0, 1240, 1052, 133, 48, 0, 44}, // 284
        {0, 1375, 1052, 133, 48, 0, 44}, // 285
        {0, 1072, 1252, 80, 48, 0, 27}, // 286
        {0, 1645, 452, 194, 48, 0, 65}, // 287
        {0, 1841, 452, 194, 48, 0, 65}, // 288
        {0, 1617, 352, 228, 48, 0, 76}, // 289
        {0, 2, 952, 152, 48, 0, 51}, // 290
        {0, 473, 852, 155, 48, 0, 52}, // 291
        {0, 932, 302, 230, 48, 0, 77}, // 292
        {0, 1427, 652, 156, 48, 0, 52}, // 293
        {0, 634, 752, 156, 48, 0, 52}, // 294
        {0, 1198, 102, 288, 48, 0, 96}, // 295
        {0, 1397, 2, 314, 48, 0, 105}, // 296
        {0, 1488, 102, 281, 48, 0, 94}, // 297
        {0, 1573, 202, 256, 48, 0, 85}, // 298
        {0, 1447, 252, 231, 48, 0, 77}, // 299
        {0, 372, 2, 351, 48, 0, 117}, // 300
        {0, 2, 52, 305, 48, 0, 102}, // 301
        {0, 1062, 2, 333, 48, 0, 111}, // 302
        {0, 302, 102, 297, 48, 0, 99}, // 303
        {0, 2, 202, 260, 48, 0, 87}, // 304
        {0, 611, 52, 298, 48, 0, 99}, // 305
        {0, 688, 402, 224, 48, 0, 75}, // 306
        {0, 911, 52, 298, 48, 0, 99}, // 307
        {0, 601, 102, 297, 48, 0, 99}, // 308
        {0, 725, 2, 335, 48, 0, 112}, // 309
        {0, 264, 202, 260, 48, 0, 87}, // 310
        {0, 424, 452, 209, 48, 0, 70}, // 311
        {0, 747, 252, 232, 48, 0, 77}, // 312
        {0, 526, 202, 260, 48, 0, 87}, // 313
        {0, 1344, 152, 261, 48, 0, 87}, // 314
        {0, 1607, 152, 261, 48, 0, 87}, // 315
        {0, 1211, 52, 298, 48, 0, 99}, // 316
        {0, 788, 202, 260, 48, 0, 87}, // 317
        {0, 900, 102, 296, 48, 0, 99}, // 318
        {0, 1080, 152, 262, 48, 0, 87}, // 319
        {0, 1050, 202, 260, 48, 0, 87}, // 320
        {0, 1312, 202, 259, 48, 0, 86}, // 321
        {0, 977, 502, 193, 48, 0, 64}, // 322
        {0, 1511, 52, 298, 48, 0, 99}, // 323
        {0, 2, 102, 298, 48, 0, 99}, // 324
        {0, 1592, 602, 157, 48, 0, 52}, // 325
        {0, 1680, 252, 231, 48, 0, 77}, // 326
        {0, 1501, 1102, 119, 48, 0, 40}, // 327
        {0, 792, 752, 156, 48, 0, 52}, // 328
        {0, 1751, 602, 157, 48, 0, 52}, // 329
        {0, 1859, 302, 173, 48, 0, 58}, // 330
        {0, 933, 902, 153, 48, 0, 51}, // 331
        {0, 158, 902, 153, 48, 0, 51}, // 332
        {0, 460, 402, 226, 48, 0, 75}, // 333
        {0, 2, 552, 173, 48, 0, 58}, // 334
        {0, 1870, 152, 174, 48, 0, 58}, // 335
        {0, 1530, 952, 150, 48, 0, 50}, // 336
        {0, 2, 302, 231, 48, 0, 77}, // 337
        {0, 950, 752, 156, 48, 0, 52}, // 338
        {0, 1751, 602, 157, 48, 0, 52}, // 339
        {0, 2, 152, 269, 48, 0, 90}, // 340
        {0, 259, 252, 252, 48, 0, 84}, // 341
        {0, 1713, 2, 306, 48, 0, 102}, // 342
        {0, 158, 902, 153, 48, 0, 51}, // 343
        {0, 309, 52, 300, 48, 0, 100}, // 344
        {0, 2, 2, 368, 48, 0, 123}, // 345
        {0, 460, 402, 226, 48, 0, 75}, // 346
        {0, 1164, 302, 230, 48, 0, 77}, // 347
        {0, 630, 852, 155, 48, 0, 52}, // 348
        {0, 1640, 1252, 78, 48, 0, 26}, // 349
        {0, 235, 302, 231, 48, 0, 77}, // 350
        {0, 1479, 1252, 79, 48, 0, 26}, // 351
        {0, 838, 1152, 113, 48, 0, 38}, // 352
        {0, 1108, 752, 156, 48, 0, 52}, // 353
        {0, 1266, 752, 156, 48, 0, 52}, // 354
        {0, 1396, 302, 230, 48, 0, 77}, // 355
        {0, 926, 352, 229, 48, 0, 76}, // 356
        {0, 1154, 1252, 80, 48, 0, 27}, // 357
        {0, 2, 652, 157, 48, 0, 52}, // 358
        {0, 123, 1152, 119, 48, 0, 40}, // 359
        {0, 161, 652, 157, 48, 0, 52}, // 360
        {0, 168, 1252, 81, 48, 0, 27}, // 361
        {0, 251, 1252, 81, 48, 0, 27}, // 362
        {0, 1424, 752, 156, 48, 0, 52}, // 363
        {0, 428, 1202, 83, 48, 0, 28}, // 364
        {0, 153, 1002, 149, 48, 0, 50}, // 365
        {0, 1088, 902, 153, 48, 0, 51}, // 366
        {0, 1353, 1202, 82, 48, 0, 27}, // 367
        {0, 1582, 752, 156, 48, 0, 52}, // 368
        {0, 1437, 1202, 82, 48, 0, 27}, // 369
        {0, 2, 252, 255, 48, 0, 85}, // 370
        {0, 1740, 752, 156, 48, 0, 52}, // 371
        {0, 1501, 1102, 119, 48, 0, 40}, // 372
        {0, 1137, 552, 158, 48, 0, 53}, // 373
        {0, 144, 1052, 140, 48, 0, 47}, // 374
        {0, 1297, 552, 158, 48, 0, 53}, // 375
        {0, 2, 802, 156, 48, 0, 52}, // 376
        {0, 1243, 902, 153, 48, 0, 51}, // 377
        {0, 273, 152, 268, 48, 0, 89}, // 378
        {0, 1752, 502, 188, 48, 0, 63}, // 379
        {0, 320, 652, 157, 48, 0, 52}, // 380
        {0, 921, 952, 151, 48, 0, 50}, // 381
    },
    { // kor
        {0, 1007, 1352, 119, 48, 0, 40}, // 0
        {0, 467, 1202, 152, 48, 0, 51}, // 1
        {0, 1007, 1352, 119, 48, 0, 40}, // 2
        {0, 467, 1202, 152, 48, 0, 51}, // 3
        {0, 168, 1152, 163, 48, 0, 54}, // 4
        {0, 261, 1352, 126, 48, 0, 42}, // 5
        {0, 1362, 952, 167, 48, 0, 56}, // 6
        {0, 1234, 802, 202, 48, 0, 67}, // 7
        {0, 1027, 502, 253, 48, 0, 84}, // 8
        {0, 1846, 802, 200, 48, 0, 67}, // 9
        {0, 1531, 952, 167, 48, 0, 56}, // 10
        {0, 1221, 602, 240, 48, 0, 80}, // 11
        {0, 2, 952, 168, 48, 0, 56}, // 12
        {0, 1700, 952, 167, 48, 0, 56}, // 13
        {0, 1027, 502, 253, 48, 0, 84}, // 14
        {0, 1846, 802, 200, 48, 0, 67}, // 15
        {0, 1221, 602, 240, 48, 0, 80}, // 16
        {0, 172, 952, 168, 48, 0, 56}, // 17
        {0, 1869, 952, 167, 48, 0, 56}, // 18
        {0, 2, 1002, 167, 48, 0, 56}, // 19
        {0, 1772, 1252, 139, 48, 0, 46}, // 20
        {0, 172, 952, 168, 48, 0, 56}, // 21
        {0, 1438, 802, 202, 48, 0, 67}, // 22
        {0, 735, 602, 241, 48, 0, 80}, // 23
        {0, 333, 1152, 163, 48, 0, 54}, // 24
        {0, 1079, 1202, 149, 48, 0, 50}, // 25
        {0, 1892, 752, 153, 48, 0, 51}, // 26
        {0, 1328, 1452, 78, 48, 0, 26}, // 27
        {0, 796, 1502, 76, 48, 0, 25}, // 28
        {0, 482, 702, 237, 48, 0, 79}, // 29
        {0, 1595, 202, 313, 48, 0, 104}, // 30
        {0, 674, 1052, 165, 48, 0, 55}, // 31
        {0, 1463, 602, 240, 48, 0, 80}, // 32
        {0, 1016, 1002, 166, 48, 0, 55}, // 33
        {0, 1184, 1002, 166, 48, 0, 55}, // 34
        {0, 621, 1202, 151, 48, 0, 50}, // 35
        {0, 467, 1202, 152, 48, 0, 51}, // 36
        {0, 841, 1052, 165, 48, 0, 55}, // 37
        {0, 1511, 1402, 110, 48, 0, 37}, // 38
        {0, 1008, 1052, 165, 48, 0, 55}, // 39
        {0, 1408, 1452, 78, 48, 0, 26}, // 40
        {0, 191, 1452, 80, 48, 0, 27}, // 41
        {0, 591, 1402, 114, 48, 0, 38}, // 42
        {0, 1642, 802, 202, 48, 0, 67}, // 43
        {0, 414, 802, 203, 48, 0, 68}, // 44
        {0, 273, 1452, 80, 48, 0, 27}, // 45
        {0, 1488, 1452, 78, 48, 0, 26}, // 46
        {0, 1568, 1452, 78, 48, 0, 26}, // 47
        {0, 1648, 1452, 78, 48, 0, 26}, // 48
        {0, 1027, 502, 253, 48, 0, 84}, // 49
        {0, 1053, 152, 325, 48, 0, 108}, // 50
        {0, 1846, 802, 200, 48, 0, 67}, // 51
        {0, 1128, 1352, 118, 48, 0, 39}, // 52
        {0, 767, 902, 182, 48, 0, 61}, // 53
        {0, 437, 1452, 79, 48, 0, 26}, // 54
        {0, 1839, 252, 207, 48, 0, 69}, // 55
        {0, 437, 1452, 79, 48, 0, 26}, // 56
        {0, 2, 102, 354, 48, 0, 118}, // 57
        {0, 1274, 752, 204, 48, 0, 68}, // 58
        {0, 978, 602, 241, 48, 0, 80}, // 59
        {0, 1728, 1452, 78, 48, 0, 26}, // 60
        {0, 518, 1452, 79, 48, 0, 26}, // 61
        {0, 1621, 1152, 155, 48, 0, 52}, // 62
        {0, 1705, 602, 240, 48, 0, 80}, // 63
        {0, 342, 952, 168, 48, 0, 56}, // 64
        {0, 498, 1152, 163, 48, 0, 54}, // 65
        {}, // 66
        {}, // 67
        {0, 1480, 752, 204, 48, 0, 68}, // 68
        {0, 2, 652, 240, 48, 0, 80}, // 69
        {0, 1933, 1152, 113, 48, 0, 38}, // 70
        {0, 171, 1002, 167, 48, 0, 56}, // 71
        {0, 132, 1352, 127, 48, 0, 42}, // 72
        {0, 860, 752, 205, 48, 0, 68}, // 73
        {0, 1049, 452, 256, 48, 0, 85}, // 74
        {0, 1007, 1352, 119, 48, 0, 40}, // 75
        {0, 467, 1202, 152, 48, 0, 51}, // 76
        {0, 1778, 1152, 153, 48, 0, 51}, // 77
        {0, 1212, 652, 239, 48, 0, 80}, // 78
        {0, 512, 952, 168, 48, 0, 56}, // 79
        {0, 1480, 752, 204, 48, 0, 68}, // 80
        {0, 2, 652, 240, 48, 0, 80}, // 81
        {0, 1431, 352, 277, 48, 0, 92}, // 82
        {0, 1424, 852, 200, 48, 0, 67}, // 83
        {0, 1828, 852, 199, 48, 0, 66}, // 84
        {0, 317, 252, 312, 48, 0, 104}, // 85
        {0, 1686, 752, 204, 48, 0, 68}, // 86
        {0, 1626, 852, 200, 48, 0, 67}, // 87
        {0, 259, 502, 254, 48, 0, 85}, // 88
        {0, 2, 802, 204, 48, 0, 68}, // 89
        {0, 340, 1002, 167, 48, 0, 56}, // 90
        {0, 1007, 1352, 119, 48, 0, 40}, // 91
        {0, 467, 1202, 152, 48, 0, 51}, // 92
        {0, 1352, 1002, 166, 48, 0, 55}, // 93
        {0, 1520, 1002, 166, 48, 0, 55}, // 94
        {0, 2, 352, 290, 48, 0, 97}, // 95
        {0, 1688, 1002, 166, 48, 0, 55}, // 96
        {0, 509, 1002, 167, 48, 0, 56}, // 97
        {0, 1175, 1052, 165, 48, 0, 55}, // 98
        {0, 1453, 652, 239, 48, 0, 80}, // 99
        {0, 1007, 1352, 119, 48, 0, 40}, // 100
        {0, 467, 1202, 152, 48, 0, 51}, // 101
        {0, 1342, 1052, 165, 48, 0, 55}, // 102
        {0, 1856, 1002, 166, 48, 0, 55}, // 103
        {0, 2, 1052, 166, 48, 0, 55}, // 104
        {0, 1509, 1052, 165, 48, 0, 55}, // 105
        {0, 1792, 502, 252, 48, 0, 84}, // 106
        {0, 515, 502, 254, 48, 0, 85}, // 107
        {0, 1307, 452, 255, 48, 0, 85}, // 108
        {0, 1212, 652, 239, 48, 0, 80}, // 109
        {0, 1480, 752, 204, 48, 0, 68}, // 110
        {0, 2, 652, 240, 48, 0, 80}, // 111
        {0, 512, 952, 168, 48, 0, 56}, // 112
        {0, 1686, 752, 204, 48, 0, 68}, // 113
        {0, 1626, 852, 200, 48, 0, 67}, // 114
        {0, 558, 402, 274, 48, 0, 91}, // 115
        {0, 1771, 102, 275, 48, 0, 92}, // 116
        {0, 678, 1002, 167, 48, 0, 56}, // 117
        {0, 1778, 1152, 153, 48, 0, 51}, // 118
        {0, 599, 1452, 79, 48, 0, 26}, // 119
        {0, 336, 1102, 164, 48, 0, 55}, // 120
        {0, 619, 802, 203, 48, 0, 68}, // 121
        {0, 824, 802, 203, 48, 0, 68}, // 122
        {0, 2, 852, 202, 48, 0, 67}, // 123
        {0, 244, 652, 240, 48, 0, 80}, // 124
        {0, 1007, 1352, 119, 48, 0, 40}, // 125
        {0, 467, 1202, 152, 48, 0, 51}, // 126
        {0, 1282, 502, 253, 48, 0, 84}, // 127
        {0, 764, 552, 250, 48, 0, 83}, // 128
        {0, 1007, 1352, 119, 48, 0, 40}, // 129
        {0, 467, 1202, 152, 48, 0, 51}, // 130
        {0, 1368, 1352, 117, 48, 0, 39}, // 131
        {0, 1686, 752, 204, 48, 0, 68}, // 132
        {0, 978, 602, 241, 48, 0, 80}, // 133
        {0, 1626, 852, 200, 48, 0, 67}, // 134
        {0, 1989, 352, 41, 48, 0, 14}, // 135
        {0, 1283, 1402, 112, 48, 0, 37}, // 136
        {0, 1808, 1452, 78, 48, 0, 26}, // 137
        {0, 1147, 1152, 156, 48, 0, 52}, // 138
        {0, 1725, 1352, 116, 48, 0, 39}, // 139
        {0, 680, 1452, 79, 48, 0, 26}, // 140
        {0, 601, 302, 295, 48, 0, 98}, // 141
        {0, 789, 452, 258, 48, 0, 86}, // 142
        {0, 934, 252, 300, 48, 0, 100}, // 143
        {0, 1644, 402, 262, 48, 0, 87}, // 144
        {0, 1538, 252, 299, 48, 0, 100}, // 145
        {0, 2, 452, 262, 48, 0, 87}, // 146
        {0, 1236, 252, 300, 48, 0, 100}, // 147
        {0, 1379, 402, 263, 48, 0, 88}, // 148
        {0, 707, 1402, 114, 48, 0, 38}, // 149
        {0, 1735, 1402, 105, 48, 0, 35}, // 150
        {0, 1397, 1402, 112, 48, 0, 37}, // 151
        {0, 1842, 1402, 103, 48, 0, 34}, // 152
        {0, 823, 1402, 113, 48, 0, 38}, // 153
        {0, 2, 1452, 103, 48, 0, 34}, // 154
        {0, 1948, 52, 93, 48, 0, 31}, // 155
        {0, 1961, 1352, 84, 48, 0, 28}, // 156
        {0, 1947, 1402, 87, 48, 0, 29}, // 157
        {0, 1888, 1452, 78, 48, 0, 26}, // 158
        {0, 1947, 602, 91, 48, 0, 30}, // 159
        {0, 107, 1452, 82, 48, 0, 27}, // 160
        {0, 1564, 452, 255, 48, 0, 85}, // 161
        {0, 1773, 1302, 131, 48, 0, 44}, // 162
        {0, 687, 1302, 134, 48, 0, 45}, // 163
        {0, 823, 1302, 134, 48, 0, 45}, // 164
        {0, 959, 1302, 134, 48, 0, 45}, // 165
        {0, 1095, 1302, 134, 48, 0, 45}, // 166
        {0, 1910, 202, 135, 48, 0, 45}, // 167
        {0, 322, 1502, 77, 48, 0, 26}, // 168
        {0, 1843, 1352, 116, 48, 0, 39}, // 169
        {0, 761, 1452, 79, 48, 0, 26}, // 170
        {0, 1676, 1052, 165, 48, 0, 55}, // 171
        {0, 842, 1452, 79, 48, 0, 26}, // 172
        {0, 170, 1052, 166, 48, 0, 55}, // 173
        {0, 1968, 1452, 78, 48, 0, 26}, // 174
        {0, 2, 1502, 78, 48, 0, 26}, // 175
        {0, 1192, 1252, 144, 48, 0, 48}, // 176
        {0, 1305, 1152, 156, 48, 0, 52}, // 177
        {0, 1493, 902, 175, 48, 0, 58}, // 178
        {0, 191, 1452, 80, 48, 0, 27}, // 179
        {0, 1338, 1252, 144, 48, 0, 48}, // 180
        {0, 1230, 1202, 149, 48, 0, 50}, // 181
        {0, 1630, 1252, 140, 48, 0, 47}, // 182
        {0, 1913, 1252, 133, 48, 0, 44}, // 183
        {0, 897, 1252, 146, 48, 0, 49}, // 184
        {0, 1532, 1202, 148, 48, 0, 49}, // 185
        {0, 1484, 1252, 144, 48, 0, 48}, // 186
        {0, 152, 1252, 147, 48, 0, 49}, // 187
        {0, 301, 1252, 147, 48, 0, 49}, // 188
        {0, 450, 1252, 147, 48, 0, 49}, // 189
        {0, 599, 1252, 147, 48, 0, 49}, // 190
        {0, 1682, 1202, 148, 48, 0, 49}, // 191
        {0, 1381, 1202, 149, 48, 0, 50}, // 192
        {0, 1832, 1202, 148, 48, 0, 49}, // 193
        {0, 748, 1252, 147, 48, 0, 49}, // 194
        {0, 1423, 702, 220, 48, 0, 73}, // 195
        {0, 437, 1452, 79, 48, 0, 26}, // 196
        {0, 82, 1502, 78, 48, 0, 26}, // 197
        {0, 1328, 1452, 78, 48, 0, 26}, // 198
        {0, 502, 1102, 164, 48, 0, 55}, // 199
        {0, 206, 852, 201, 48, 0, 67}, // 200
        {0, 409, 852, 201, 48, 0, 67}, // 201
        {0, 2, 702, 238, 48, 0, 79}, // 202
        {0, 1487, 1352, 117, 48, 0, 39}, // 203
        {0, 1863, 702, 183, 48, 0, 61}, // 204
        {0, 2, 902, 195, 48, 0, 65}, // 205
        {0, 219, 752, 214, 48, 0, 71}, // 206
        {0, 923, 1452, 79, 48, 0, 26}, // 207
        {0, 1315, 902, 176, 48, 0, 59}, // 208
        {0, 847, 1002, 167, 48, 0, 56}, // 209
        {0, 2, 1202, 153, 48, 0, 51}, // 210
        {0, 1998, 552, 41, 48, 0, 14}, // 211
        {0, 828, 1152, 158, 48, 0, 53}, // 212
        {0, 528, 452, 259, 48, 0, 86}, // 213
        {0, 157, 1202, 153, 48, 0, 51}, // 214
        {0, 312, 1202, 153, 48, 0, 51}, // 215
        {0, 1248, 1352, 118, 48, 0, 39}, // 216
        {0, 322, 1502, 77, 48, 0, 26}, // 217
        {0, 1623, 1402, 110, 48, 0, 37}, // 218
        {0, 938, 1402, 113, 48, 0, 38}, // 219
        {0, 1968, 1452, 78, 48, 0, 26}, // 220
        {0, 1906, 1302, 128, 48, 0, 43}, // 221
        {0, 1487, 1352, 117, 48, 0, 39}, // 222
        {0, 1998, 552, 41, 48, 0, 14}, // 223
        {0, 1192, 702, 229, 48, 0, 76}, // 224
        {0, 517, 1352, 121, 48, 0, 40}, // 225
        {0, 2, 1402, 116, 48, 0, 39}, // 226
        {0, 120, 1402, 116, 48, 0, 39}, // 227
        {0, 763, 1352, 120, 48, 0, 40}, // 228
        {0, 162, 1502, 78, 48, 0, 26}, // 229
        {0, 668, 1102, 164, 48, 0, 55}, // 230
        {0, 834, 1102, 164, 48, 0, 55}, // 231
        {0, 612, 852, 201, 48, 0, 67}, // 232
        {0, 1000, 1102, 164, 48, 0, 55}, // 233
        {0, 294, 352, 288, 48, 0, 96}, // 234
        {0, 401, 1502, 77, 48, 0, 26}, // 235
        {0, 1342, 1052, 165, 48, 0, 55}, // 236
        {0, 2, 1352, 128, 48, 0, 43}, // 237
        {0, 1004, 1452, 79, 48, 0, 26}, // 238
        {0, 480, 1502, 77, 48, 0, 26}, // 239
        {0, 1808, 1452, 78, 48, 0, 26}, // 240
        {0, 355, 1452, 80, 48, 0, 27}, // 241
        {0, 559, 1502, 77, 48, 0, 26}, // 242
        {0, 1509, 1052, 165, 48, 0, 55}, // 243
        {0, 2, 1052, 166, 48, 0, 55}, // 244
        {0, 2, 752, 215, 48, 0, 72}, // 245
        {0, 1935, 652, 111, 48, 0, 37}, // 246
        {0, 1843, 1052, 165, 48, 0, 55}, // 247
        {0, 2, 552, 252, 48, 0, 84}, // 248
        {0, 638, 1502, 77, 48, 0, 26}, // 249
        {0, 1166, 1102, 164, 48, 0, 55}, // 250
        {0, 682, 952, 168, 48, 0, 56}, // 251
        {0, 1537, 502, 253, 48, 0, 84}, // 252
        {0, 242, 1502, 78, 48, 0, 26}, // 253
        {0, 582, 902, 183, 48, 0, 61}, // 254
        {0, 191, 1452, 80, 48, 0, 27}, // 255
        {0, 437, 1452, 79, 48, 0, 26}, // 256
        {0, 82, 1502, 78, 48, 0, 26}, // 257
        {0, 717, 1502, 77, 48, 0, 26}, // 258
        {0, 256, 552, 252, 48, 0, 84}, // 259
        {0, 510, 552, 252, 48, 0, 84}, // 260
        {0, 1067, 752, 205, 48, 0, 68}, // 261
        {0, 852, 952, 168, 48, 0, 56}, // 262
        {0, 1193, 302, 292, 48, 0, 97}, // 263
        {0, 1332, 1102, 164, 48, 0, 55}, // 264
        {0, 1487, 302, 291, 48, 0, 97}, // 265
        {0, 435, 752, 214, 48, 0, 71}, // 266
        {0, 1508, 552, 243, 48, 0, 81}, // 267
        {0, 1753, 552, 243, 48, 0, 81}, // 268
        {0, 486, 652, 240, 48, 0, 80}, // 269
        {0, 266, 452, 260, 48, 0, 87}, // 270
        {0, 640, 1352, 121, 48, 0, 40}, // 271
        {0, 238, 1402, 116, 48, 0, 39}, // 272
        {0, 356, 1402, 116, 48, 0, 39}, // 273
        {0, 885, 1352, 120, 48, 0, 40}, // 274
        {0, 338, 1052, 166, 48, 0, 55}, // 275
        {0, 1639, 1302, 132, 48, 0, 44}, // 276
        {0, 2, 1302, 135, 48, 0, 45}, // 277
        {0, 1231, 1302, 134, 48, 0, 45}, // 278
        {0, 1367, 1302, 134, 48, 0, 45}, // 279
        {0, 1503, 1302, 134, 48, 0, 45}, // 280
        {0, 139, 1302, 135, 48, 0, 45}, // 281
        {0, 1908, 402, 137, 48, 0, 46}, // 282
        {0, 276, 1302, 135, 48, 0, 45}, // 283
        {0, 413, 1302, 135, 48, 0, 45}, // 284
        {0, 550, 1302, 135, 48, 0, 45}, // 285
        {0, 1085, 1452, 79, 48, 0, 26}, // 286
        {0, 815, 852, 201, 48, 0, 67}, // 287
        {0, 1018, 852, 201, 48, 0, 67}, // 288
        {0, 1307, 452, 255, 48, 0, 85}, // 289
        {0, 247, 602, 242, 48, 0, 81}, // 290
        {0, 1135, 902, 178, 48, 0, 59}, // 291
        {0, 2, 1102, 165, 48, 0, 55}, // 292
        {0, 1029, 802, 203, 48, 0, 68}, // 293
        {0, 358, 102, 353, 48, 0, 118}, // 294
        {0, 303, 302, 296, 48, 0, 99}, // 295
        {0, 1380, 152, 324, 48, 0, 108}, // 296
        {0, 1812, 2, 234, 48, 0, 78}, // 297
        {0, 1110, 402, 267, 48, 0, 89}, // 298
        {0, 631, 252, 301, 48, 0, 100}, // 299
        {0, 2, 2, 526, 48, 0, 175}, // 300
        {0, 2, 52, 400, 48, 0, 133}, // 301
        {0, 970, 2, 425, 48, 0, 142}, // 302
        {0, 713, 102, 351, 48, 0, 117}, // 303
        {0, 1151, 352, 278, 48, 0, 93}, // 304
        {0, 324, 202, 316, 48, 0, 105}, // 305
        {0, 1694, 652, 239, 48, 0, 80}, // 306
        {0, 1419, 102, 350, 48, 0, 117}, // 307
        {0, 2, 302, 299, 48, 0, 100}, // 308
        {0, 1582, 52, 364, 48, 0, 121}, // 309
        {0, 798, 52, 390, 48, 0, 130}, // 310
        {0, 584, 352, 283, 48, 0, 94}, // 311
        {0, 704, 152, 347, 48, 0, 116}, // 312
        {0, 530, 2, 438, 48, 0, 146}, // 313
        {0, 1190, 52, 390, 48, 0, 130}, // 314
        {0, 2, 402, 276, 48, 0, 92}, // 315
        {0, 2, 252, 313, 48, 0, 104}, // 316
        {0, 642, 202, 316, 48, 0, 105}, // 317
        {0, 1397, 2, 413, 48, 0, 138}, // 318
        {0, 1278, 202, 315, 48, 0, 105}, // 319
        {0, 960, 202, 316, 48, 0, 105}, // 320
        {0, 1066, 102, 351, 48, 0, 117}, // 321
        {0, 242, 702, 238, 48, 0, 79}, // 322
        {0, 2, 152, 349, 48, 0, 116}, // 323
        {0, 353, 152, 349, 48, 0, 116}, // 324
        {0, 728, 652, 240, 48, 0, 80}, // 325
        {0, 1016, 552, 244, 48, 0, 81}, // 326
        {0, 1498, 1102, 164, 48, 0, 55}, // 327
        {0, 169, 1102, 165, 48, 0, 55}, // 328
        {0, 1664, 1102, 164, 48, 0, 55}, // 329
        {0, 199, 902, 192, 48, 0, 64}, // 330
        {0, 1830, 1102, 164, 48, 0, 55}, // 331
        {0, 1821, 452, 225, 48, 0, 75}, // 332
        {0, 506, 1052, 166, 48, 0, 55}, // 333
        {0, 951, 902, 182, 48, 0, 61}, // 334
        {0, 393, 902, 187, 48, 0, 62}, // 335
        {0, 1262, 552, 244, 48, 0, 81}, // 336
        {0, 2, 502, 255, 48, 0, 85}, // 337
        {0, 389, 1352, 126, 48, 0, 42}, // 338
        {0, 1664, 1102, 164, 48, 0, 55}, // 339
        {0, 898, 302, 293, 48, 0, 98}, // 340
        {0, 1780, 302, 264, 48, 0, 88}, // 341
        {0, 960, 702, 230, 48, 0, 77}, // 342
        {0, 1821, 452, 225, 48, 0, 75}, // 343
        {0, 1706, 152, 320, 48, 0, 107}, // 344
        {0, 404, 52, 392, 48, 0, 131}, // 345
        {0, 506, 1052, 166, 48, 0, 55}, // 346
        {0, 1022, 952, 168, 48, 0, 56}, // 347
        {0, 663, 1152, 163, 48, 0, 54}, // 348
        {0, 518, 1452, 79, 48, 0, 26}, // 349
        {0, 1645, 702, 216, 48, 0, 72}, // 350
        {0, 162, 1502, 78, 48, 0, 26}, // 351
        {0, 1053, 1402, 113, 48, 0, 38}, // 352
        {0, 1463, 1152, 156, 48, 0, 52}, // 353
        {0, 970, 652, 240, 48, 0, 80}, // 354
        {0, 869, 352, 280, 48, 0, 93}, // 355
        {0, 491, 602, 242, 48, 0, 81}, // 356
        {0, 1842, 902, 169, 48, 0, 56}, // 357
        {0, 2, 1252, 148, 48, 0, 49}, // 358
        {0, 1166, 1452, 79, 48, 0, 26}, // 359
        {0, 2, 602, 243, 48, 0, 81}, // 360
        {0, 1168, 1402, 113, 48, 0, 38}, // 361
        {0, 1606, 1352, 117, 48, 0, 39}, // 362
        {0, 721, 702, 237, 48, 0, 79}, // 363
        {0, 1247, 1452, 79, 48, 0, 26}, // 364
        {0, 1710, 352, 277, 48, 0, 92}, // 365
        {0, 834, 402, 274, 48, 0, 91}, // 366
        {0, 927, 1202, 150, 48, 0, 50}, // 367
        {0, 2, 1152, 164, 48, 0, 55}, // 368
        {0, 474, 1402, 115, 48, 0, 38}, // 369
        {0, 2, 202, 320, 48, 0, 107}, // 370
        {0, 1670, 902, 170, 48, 0, 57}, // 371
        {0, 796, 1502, 76, 48, 0, 25}, // 372
        {0, 1221, 852, 201, 48, 0, 67}, // 373
        {0, 1045, 1252, 145, 48, 0, 48}, // 374
        {0, 651, 752, 207, 48, 0, 69}, // 375
        {0, 280, 402, 276, 48, 0, 92}, // 376
        {0, 1192, 952, 168, 48, 0, 56}, // 377
        {0, 771, 502, 254, 48, 0, 85}, // 378
        {0, 208, 802, 204, 48, 0, 68}, // 379
        {0, 988, 1152, 157, 48, 0, 52}, // 380
        {0, 774, 1202, 151, 48, 0, 50}, // 381
    },
    { // rus
        {0, 475, 822, 233, 40, 0, 93}, // 0
        {0, 1532, 1396, 96, 40, 0, 38}, // 1
        {0, 475, 822, 233, 40, 0, 93}, // 2
        {0, 1532, 1396, 96, 40, 0, 38}, // 3
        {0, 1650, 576, 268, 40, 0, 107}, // 4
        {0, 648, 986, 212, 40, 0, 85}, // 5
        {0, 494, 740, 242, 40, 0, 97}, // 6
        {0, 239, 822, 234, 40, 0, 94}, // 7
        {0, 318, 453, 313, 40, 0, 125}, // 8
        {0, 1751, 494, 286, 40, 0, 114}, // 9
        {0, 759, 699, 248, 40, 0, 99}, // 10
        {0, 1779, 2, 267, 40, 0, 107}, // 11
        {0, 1756, 699, 244, 40, 0, 98}, // 12
        {0, 1537, 945, 214, 40, 0, 86}, // 13
        {0, 318, 453, 313, 40, 0, 125}, // 14
        {0, 1751, 494, 286, 40, 0, 114}, // 15
        {0, 1779, 2, 267, 40, 0, 107}, // 16
        {0, 1826, 125, 220, 40, 0, 88}, // 17
        {0, 722, 781, 237, 40, 0, 95}, // 18
        {0, 1933, 1150, 112, 40, 0, 45}, // 19
        {0, 1140, 904, 221, 40, 0, 88}, // 20
        {0, 1826, 125, 220, 40, 0, 88}, // 21
        {0, 1309, 412, 314, 40, 0, 126}, // 22
        {0, 766, 248, 376, 40, 0, 150}, // 23
        {0, 1625, 412, 314, 40, 0, 126}, // 24
        {0, 245, 1355, 118, 40, 0, 47}, // 25
        {0, 665, 945, 216, 40, 0, 86}, // 26
        {0, 1661, 1027, 200, 40, 0, 80}, // 27
        {0, 344, 371, 338, 40, 0, 135}, // 28
        {0, 1509, 699, 245, 40, 0, 98}, // 29
        {0, 1144, 248, 372, 40, 0, 149}, // 30
        {0, 279, 576, 274, 40, 0, 110}, // 31
        {0, 660, 412, 323, 40, 0, 129}, // 32
        {0, 1173, 494, 287, 40, 0, 115}, // 33
        {0, 1337, 617, 263, 40, 0, 105}, // 34
        {0, 1239, 1232, 145, 40, 0, 58}, // 35
        {0, 1532, 1396, 96, 40, 0, 38}, // 36
        {0, 2, 904, 227, 40, 0, 91}, // 37
        {0, 368, 1150, 176, 40, 0, 70}, // 38
        {0, 793, 1068, 194, 40, 0, 78}, // 39
        {0, 98, 1437, 93, 40, 0, 37}, // 40
        {0, 1864, 453, 182, 40, 0, 73}, // 41
        {0, 1921, 986, 125, 40, 0, 50}, // 42
        {0, 688, 904, 225, 40, 0, 90}, // 43
        {0, 1438, 781, 235, 40, 0, 94}, // 44
        {0, 1969, 945, 75, 40, 0, 30}, // 45
        {0, 602, 1355, 115, 40, 0, 46}, // 46
        {0, 1386, 1232, 144, 40, 0, 58}, // 47
        {0, 1958, 1191, 87, 40, 0, 35}, // 48
        {0, 270, 617, 265, 40, 0, 106}, // 49
        {0, 202, 1068, 195, 40, 0, 78}, // 50
        {0, 1751, 494, 286, 40, 0, 114}, // 51
        {0, 2, 1109, 188, 40, 0, 75}, // 52
        {0, 1743, 166, 294, 40, 0, 118}, // 53
        {0, 1630, 1396, 96, 40, 0, 38}, // 54
        {0, 1024, 371, 335, 40, 0, 134}, // 55
        {0, 1630, 1396, 96, 40, 0, 38}, // 56
        {0, 2, 740, 244, 40, 0, 98}, // 57
        {0, 2, 576, 275, 40, 0, 110}, // 58
        {0, 831, 576, 272, 40, 0, 109}, // 59
        {0, 1532, 1232, 144, 40, 0, 58}, // 60
        {0, 369, 1437, 82, 40, 0, 33}, // 61
        {0, 265, 658, 260, 40, 0, 104}, // 62
        {0, 248, 740, 244, 40, 0, 98}, // 63
        {0, 1675, 781, 235, 40, 0, 94}, // 64
        {0, 862, 986, 212, 40, 0, 85}, // 65
        {}, // 66
        {}, // 67
        {0, 1131, 1109, 184, 40, 0, 74}, // 68
        {0, 423, 1273, 136, 40, 0, 54}, // 69
        {0, 1185, 1068, 192, 40, 0, 77}, // 70
        {0, 1586, 904, 220, 40, 0, 88}, // 71
        {0, 1623, 1355, 106, 40, 0, 42}, // 72
        {0, 989, 1068, 194, 40, 0, 78}, // 73
        {0, 352, 330, 346, 40, 0, 138}, // 74
        {0, 475, 822, 233, 40, 0, 93}, // 75
        {0, 1512, 1355, 109, 40, 0, 44}, // 76
        {0, 2, 1068, 198, 40, 0, 79}, // 77
        {0, 789, 658, 259, 40, 0, 104}, // 78
        {0, 738, 740, 242, 40, 0, 97}, // 79
        {0, 1131, 1109, 184, 40, 0, 74}, // 80
        {0, 423, 1273, 136, 40, 0, 54}, // 81
        {0, 1200, 781, 236, 40, 0, 94}, // 82
        {0, 1379, 1068, 192, 40, 0, 77}, // 83
        {0, 1573, 1068, 192, 40, 0, 77}, // 84
        {0, 1734, 330, 308, 40, 0, 123}, // 85
        {0, 2, 535, 286, 40, 0, 114}, // 86
        {0, 1310, 658, 254, 40, 0, 102}, // 87
        {0, 1469, 740, 240, 40, 0, 96}, // 88
        {0, 399, 1068, 195, 40, 0, 78}, // 89
        {0, 883, 945, 216, 40, 0, 86}, // 90
        {0, 475, 822, 233, 40, 0, 93}, // 91
        {0, 1532, 1396, 96, 40, 0, 38}, // 92
        {0, 1009, 699, 248, 40, 0, 99}, // 93
        {0, 1753, 945, 214, 40, 0, 86}, // 94
        {0, 192, 1109, 188, 40, 0, 75}, // 95
        {0, 537, 617, 265, 40, 0, 106}, // 96
        {0, 256, 699, 250, 40, 0, 100}, // 97
        {0, 2, 781, 238, 40, 0, 95}, // 98
        {0, 1050, 658, 258, 40, 0, 103}, // 99
        {0, 475, 822, 233, 40, 0, 93}, // 100
        {0, 1532, 1396, 96, 40, 0, 38}, // 101
        {0, 710, 822, 233, 40, 0, 93}, // 102
        {0, 1071, 617, 264, 40, 0, 106}, // 103
        {0, 1602, 617, 262, 40, 0, 105}, // 104
        {0, 985, 412, 322, 40, 0, 129}, // 105
        {0, 1850, 863, 196, 40, 0, 78}, // 106
        {0, 700, 863, 228, 40, 0, 91}, // 107
        {0, 1392, 330, 340, 40, 0, 136}, // 108
        {0, 789, 658, 259, 40, 0, 104}, // 109
        {0, 1131, 1109, 184, 40, 0, 74}, // 110
        {0, 423, 1273, 136, 40, 0, 54}, // 111
        {0, 738, 740, 242, 40, 0, 97}, // 112
        {0, 2, 535, 286, 40, 0, 114}, // 113
        {0, 1310, 658, 254, 40, 0, 102}, // 114
        {0, 2, 699, 252, 40, 0, 101}, // 115
        {0, 1698, 371, 332, 40, 0, 133}, // 116
        {0, 1648, 822, 231, 40, 0, 92}, // 117
        {0, 2, 1068, 198, 40, 0, 79}, // 118
        {0, 1163, 1191, 157, 40, 0, 63}, // 119
        {0, 804, 617, 265, 40, 0, 106}, // 120
        {0, 840, 1027, 204, 40, 0, 82}, // 121
        {0, 1105, 576, 271, 40, 0, 108}, // 122
        {0, 1252, 1150, 169, 40, 0, 68}, // 123
        {0, 2, 1191, 167, 40, 0, 67}, // 124
        {0, 475, 822, 233, 40, 0, 93}, // 125
        {0, 1532, 1396, 96, 40, 0, 38}, // 126
        {0, 1046, 1027, 204, 40, 0, 82}, // 127
        {0, 2, 453, 314, 40, 0, 126}, // 128
        {0, 475, 822, 233, 40, 0, 93}, // 129
        {0, 1532, 1396, 96, 40, 0, 38}, // 130
        {0, 384, 1314, 124, 40, 0, 50}, // 131
        {0, 2, 535, 286, 40, 0, 114}, // 132
        {0, 592, 494, 289, 40, 0, 116}, // 133
        {0, 1310, 658, 254, 40, 0, 102}, // 134
        {0, 1996, 535, 47, 40, 0, 19}, // 135
        {0, 1980, 84, 62, 40, 0, 25}, // 136
        {0, 1989, 207, 50, 40, 0, 20}, // 137
        {0, 1378, 1273, 130, 40, 0, 52}, // 138
        {0, 1332, 1396, 98, 40, 0, 39}, // 139
        {0, 758, 1437, 46, 40, 0, 18}, // 140
        {0, 1863, 1027, 181, 40, 0, 72}, // 141
        {0, 930, 863, 228, 40, 0, 91}, // 142
        {0, 570, 1109, 185, 40, 0, 74}, // 143
        {0, 1180, 822, 232, 40, 0, 93}, // 144
        {0, 1317, 1109, 184, 40, 0, 74}, // 145
        {0, 2, 863, 231, 40, 0, 92}, // 146
        {0, 1503, 1109, 184, 40, 0, 74}, // 147
        {0, 1414, 822, 232, 40, 0, 93}, // 148
        {0, 837, 1273, 135, 40, 0, 54}, // 149
        {0, 1774, 1273, 128, 40, 0, 51}, // 150
        {0, 974, 1273, 135, 40, 0, 54}, // 151
        {0, 1904, 1273, 128, 40, 0, 51}, // 152
        {0, 1912, 781, 133, 40, 0, 53}, // 153
        {0, 1920, 576, 126, 40, 0, 50}, // 154
        {0, 719, 1355, 112, 40, 0, 45}, // 155
        {0, 1941, 412, 105, 40, 0, 42}, // 156
        {0, 833, 1355, 112, 40, 0, 45}, // 157
        {0, 1731, 1355, 105, 40, 0, 42}, // 158
        {0, 1288, 1355, 110, 40, 0, 44}, // 159
        {0, 1838, 1355, 103, 40, 0, 41}, // 160
        {0, 1881, 822, 164, 40, 0, 66}, // 161
        {0, 317, 1232, 154, 40, 0, 62}, // 162
        {0, 1322, 1191, 157, 40, 0, 63}, // 163
        {0, 1890, 248, 156, 40, 0, 62}, // 164
        {0, 2, 1232, 156, 40, 0, 62}, // 165
        {0, 1481, 1191, 157, 40, 0, 63}, // 166
        {0, 1640, 1191, 157, 40, 0, 63}, // 167
        {0, 453, 1437, 80, 40, 0, 32}, // 168
        {0, 535, 1437, 78, 40, 0, 31}, // 169
        {0, 510, 1314, 124, 40, 0, 50}, // 170
        {0, 1958, 1191, 87, 40, 0, 35}, // 171
        {0, 1510, 1273, 130, 40, 0, 52}, // 172
        {0, 460, 904, 226, 40, 0, 90}, // 173
        {0, 1943, 1355, 102, 40, 0, 41}, // 174
        {0, 171, 1191, 166, 40, 0, 66}, // 175
        {0, 636, 1314, 124, 40, 0, 50}, // 176
        {0, 561, 1273, 136, 40, 0, 54}, // 177
        {0, 629, 1232, 152, 40, 0, 61}, // 178
        {0, 365, 1355, 117, 40, 0, 47}, // 179
        {0, 1728, 1396, 96, 40, 0, 38}, // 180
        {0, 2, 1396, 101, 40, 0, 40}, // 181
        {0, 1952, 740, 94, 40, 0, 38}, // 182
        {0, 193, 1437, 89, 40, 0, 36}, // 183
        {0, 1923, 1396, 94, 40, 0, 38}, // 184
        {0, 414, 1396, 100, 40, 0, 40}, // 185
        {0, 1432, 1396, 98, 40, 0, 39}, // 186
        {0, 516, 1396, 100, 40, 0, 40}, // 187
        {0, 618, 1396, 100, 40, 0, 40}, // 188
        {0, 720, 1396, 100, 40, 0, 40}, // 189
        {0, 105, 1396, 101, 40, 0, 40}, // 190
        {0, 822, 1396, 100, 40, 0, 40}, // 191
        {0, 208, 1396, 101, 40, 0, 40}, // 192
        {0, 924, 1396, 100, 40, 0, 40}, // 193
        {0, 1026, 1396, 100, 40, 0, 40}, // 194
        {0, 507, 1191, 164, 40, 0, 66}, // 195
        {0, 1630, 1396, 96, 40, 0, 38}, // 196
        {0, 687, 1437, 69, 40, 0, 28}, // 197
        {0, 1423, 1150, 168, 40, 0, 67}, // 198
        {0, 1462, 494, 287, 40, 0, 115}, // 199
        {0, 2, 617, 266, 40, 0, 106}, // 200
        {0, 883, 494, 288, 40, 0, 115}, // 201
        {0, 942, 453, 306, 40, 0, 122}, // 202
        {0, 2, 1355, 120, 40, 0, 48}, // 203
        {0, 1823, 1232, 142, 40, 0, 57}, // 204
        {0, 473, 1232, 154, 40, 0, 62}, // 205
        {0, 1875, 1109, 170, 40, 0, 68}, // 206
        {0, 2, 1437, 94, 40, 0, 38}, // 207
        {0, 1799, 1191, 157, 40, 0, 63}, // 208
        {0, 937, 1232, 150, 40, 0, 60}, // 209
        {0, 1894, 1314, 121, 40, 0, 48}, // 210
        {0, 311, 1396, 101, 40, 0, 40}, // 211
        {0, 235, 863, 231, 40, 0, 92}, // 212
        {0, 633, 453, 307, 40, 0, 123}, // 213
        {0, 1160, 863, 228, 40, 0, 91}, // 214
        {0, 1259, 699, 248, 40, 0, 99}, // 215
        {0, 484, 1355, 116, 40, 0, 46}, // 216
        {0, 453, 1437, 80, 40, 0, 32}, // 217
        {0, 1799, 289, 246, 40, 0, 98}, // 218
        {0, 508, 699, 249, 40, 0, 100}, // 219
        {0, 1943, 1355, 102, 40, 0, 41}, // 220
        {0, 2, 494, 293, 40, 0, 117}, // 221
        {0, 2, 1355, 120, 40, 0, 48}, // 222
        {0, 311, 1396, 101, 40, 0, 40}, // 223
        {0, 947, 1355, 112, 40, 0, 45}, // 224
        {0, 1689, 1109, 184, 40, 0, 74}, // 225
        {0, 2, 1150, 184, 40, 0, 74}, // 226
        {0, 757, 1109, 185, 40, 0, 74}, // 227
        {0, 944, 1109, 185, 40, 0, 74}, // 228
        {0, 1175, 1355, 111, 40, 0, 44}, // 229
        {0, 2, 986, 214, 40, 0, 86}, // 230
        {0, 1458, 1027, 201, 40, 0, 80}, // 231
        {0, 242, 781, 238, 40, 0, 95}, // 232
        {0, 945, 822, 233, 40, 0, 93}, // 233
        {0, 596, 1068, 195, 40, 0, 78}, // 234
        {0, 1532, 1396, 96, 40, 0, 38}, // 235
        {0, 710, 822, 233, 40, 0, 93}, // 236
        {0, 1252, 1027, 204, 40, 0, 82}, // 237
        {0, 615, 1437, 70, 40, 0, 28}, // 238
        {0, 1960, 1068, 83, 40, 0, 33}, // 239
        {0, 2, 1027, 208, 40, 0, 83}, // 240
        {0, 1593, 1150, 168, 40, 0, 67}, // 241
        {0, 699, 1273, 136, 40, 0, 54}, // 242
        {0, 985, 412, 322, 40, 0, 129}, // 243
        {0, 1602, 617, 262, 40, 0, 105}, // 244
        {0, 1288, 986, 209, 40, 0, 84}, // 245
        {0, 124, 1355, 119, 40, 0, 48}, // 246
        {0, 1433, 535, 280, 40, 0, 112}, // 247
        {0, 382, 1109, 186, 40, 0, 74}, // 248
        {0, 1642, 1273, 130, 40, 0, 52}, // 249
        {0, 527, 658, 260, 40, 0, 104}, // 250
        {0, 1532, 1232, 144, 40, 0, 58}, // 251
        {0, 284, 1273, 137, 40, 0, 55}, // 252
        {0, 1678, 1232, 143, 40, 0, 57}, // 253
        {0, 838, 1191, 162, 40, 0, 65}, // 254
        {0, 365, 1355, 117, 40, 0, 47}, // 255
        {0, 1630, 1396, 96, 40, 0, 38}, // 256
        {0, 687, 1437, 69, 40, 0, 28}, // 257
        {0, 160, 1232, 155, 40, 0, 62}, // 258
        {0, 482, 781, 238, 40, 0, 95}, // 259
        {0, 445, 945, 218, 40, 0, 87}, // 260
        {0, 1226, 740, 241, 40, 0, 96}, // 261
        {0, 1390, 863, 228, 40, 0, 91}, // 262
        {0, 1101, 945, 216, 40, 0, 86}, // 263
        {0, 1866, 617, 179, 40, 0, 72}, // 264
        {0, 290, 535, 286, 40, 0, 114}, // 265
        {0, 1763, 1150, 168, 40, 0, 67}, // 266
        {0, 724, 1150, 174, 40, 0, 70}, // 267
        {0, 900, 1150, 174, 40, 0, 70}, // 268
        {0, 1076, 1150, 174, 40, 0, 70}, // 269
        {0, 1767, 1068, 191, 40, 0, 76}, // 270
        {0, 212, 1027, 208, 40, 0, 83}, // 271
        {0, 1499, 986, 209, 40, 0, 84}, // 272
        {0, 1076, 986, 210, 40, 0, 84}, // 273
        {0, 1710, 986, 209, 40, 0, 84}, // 274
        {0, 555, 576, 274, 40, 0, 110}, // 275
        {0, 1770, 1314, 122, 40, 0, 49}, // 276
        {0, 762, 1314, 124, 40, 0, 50}, // 277
        {0, 888, 1314, 124, 40, 0, 50}, // 278
        {0, 1014, 1314, 124, 40, 0, 50}, // 279
        {0, 130, 1314, 125, 40, 0, 50}, // 280
        {0, 1140, 1314, 124, 40, 0, 50}, // 281
        {0, 257, 1314, 125, 40, 0, 50}, // 282
        {0, 1266, 1314, 124, 40, 0, 50}, // 283
        {0, 1392, 1314, 124, 40, 0, 50}, // 284
        {0, 1518, 1314, 124, 40, 0, 50}, // 285
        {0, 1967, 1232, 79, 40, 0, 32}, // 286
        {0, 1711, 740, 239, 40, 0, 96}, // 287
        {0, 1620, 863, 228, 40, 0, 91}, // 288
        {0, 1392, 330, 340, 40, 0, 136}, // 289
        {0, 1149, 535, 282, 40, 0, 113}, // 290
        {0, 2, 1109, 188, 40, 0, 75}, // 291
        {0, 1002, 1191, 159, 40, 0, 64}, // 292
        {0, 2, 412, 328, 40, 0, 131}, // 293
        {0, 366, 289, 360, 40, 0, 144}, // 294
        {0, 2, 658, 261, 40, 0, 104}, // 295
        {0, 1715, 535, 279, 40, 0, 112}, // 296
        {0, 961, 781, 237, 40, 0, 95}, // 297
        {0, 2, 822, 235, 40, 0, 94}, // 298
        {0, 2, 248, 382, 40, 0, 153}, // 299
        {0, 2, 2, 646, 40, 0, 258}, // 300
        {0, 2, 125, 474, 40, 0, 190}, // 301
        {0, 1317, 166, 424, 40, 0, 170}, // 302
        {0, 1015, 84, 481, 40, 0, 192}, // 303
        {0, 1384, 125, 440, 40, 0, 176}, // 304
        {0, 1599, 207, 388, 40, 0, 155}, // 305
        {0, 813, 207, 392, 40, 0, 157}, // 306
        {0, 2, 371, 340, 40, 0, 136}, // 307
        {0, 412, 207, 399, 40, 0, 160}, // 308
        {0, 1081, 43, 507, 40, 0, 203}, // 309
        {0, 478, 125, 452, 40, 0, 181}, // 310
        {0, 1378, 576, 270, 40, 0, 108}, // 311
        {0, 422, 1027, 208, 40, 0, 83}, // 312
        {0, 444, 166, 437, 40, 0, 175}, // 313
        {0, 1498, 84, 480, 40, 0, 192}, // 314
        {0, 1590, 43, 456, 40, 0, 182}, // 315
        {0, 558, 43, 521, 40, 0, 208}, // 316
        {0, 511, 84, 502, 40, 0, 201}, // 317
        {0, 650, 2, 569, 40, 0, 228}, // 318
        {0, 932, 125, 450, 40, 0, 180}, // 319
        {0, 1207, 207, 390, 40, 0, 156}, // 320
        {0, 2, 84, 507, 40, 0, 203}, // 321
        {0, 2, 166, 440, 40, 0, 176}, // 322
        {0, 2, 43, 554, 40, 0, 222}, // 323
        {0, 1221, 2, 556, 40, 0, 222}, // 324
        {0, 224, 945, 219, 40, 0, 88}, // 325
        {0, 728, 289, 358, 40, 0, 143}, // 326
        {0, 344, 371, 338, 40, 0, 135}, // 327
        {0, 915, 904, 223, 40, 0, 89}, // 328
        {0, 1808, 904, 220, 40, 0, 88}, // 329
        {0, 1566, 658, 254, 40, 0, 102}, // 330
        {0, 231, 904, 227, 40, 0, 91}, // 331
        {0, 578, 535, 284, 40, 0, 114}, // 332
        {0, 1518, 248, 370, 40, 0, 148}, // 333
        {0, 700, 330, 344, 40, 0, 138}, // 334
        {0, 1046, 330, 344, 40, 0, 138}, // 335
        {0, 1088, 289, 356, 40, 0, 142}, // 336
        {0, 2, 289, 362, 40, 0, 145}, // 337
        {0, 297, 494, 293, 40, 0, 117}, // 338
        {0, 1808, 904, 220, 40, 0, 88}, // 339
        {0, 684, 371, 338, 40, 0, 135}, // 340
        {0, 1250, 453, 306, 40, 0, 122}, // 341
        {0, 1319, 945, 216, 40, 0, 86}, // 342
        {0, 578, 535, 284, 40, 0, 114}, // 343
        {0, 1446, 289, 351, 40, 0, 140}, // 344
        {0, 2, 207, 408, 40, 0, 163}, // 345
        {0, 1518, 248, 370, 40, 0, 148}, // 346
        {0, 386, 248, 378, 40, 0, 151}, // 347
        {0, 1558, 453, 304, 40, 0, 122}, // 348
        {0, 369, 1437, 82, 40, 0, 33}, // 349
        {0, 883, 166, 432, 40, 0, 173}, // 350
        {0, 1175, 1355, 111, 40, 0, 44}, // 351
        {0, 1826, 1396, 95, 40, 0, 38}, // 352
        {0, 1245, 1273, 131, 40, 0, 52}, // 353
        {0, 468, 863, 230, 40, 0, 92}, // 354
        {0, 1363, 904, 221, 40, 0, 88}, // 355
        {0, 1822, 658, 224, 40, 0, 90}, // 356
        {0, 339, 1191, 166, 40, 0, 66}, // 357
        {0, 144, 1273, 138, 40, 0, 55}, // 358
        {0, 1128, 1396, 100, 40, 0, 40}, // 359
        {0, 188, 1150, 178, 40, 0, 71}, // 360
        {0, 1230, 1396, 100, 40, 0, 40}, // 361
        {0, 1061, 1355, 112, 40, 0, 45}, // 362
        {0, 218, 986, 213, 40, 0, 85}, // 363
        {0, 284, 1437, 83, 40, 0, 33}, // 364
        {0, 864, 535, 283, 40, 0, 113}, // 365
        {0, 2, 945, 220, 40, 0, 88}, // 366
        {0, 1089, 1232, 148, 40, 0, 59}, // 367
        {0, 982, 740, 242, 40, 0, 97}, // 368
        {0, 783, 1232, 152, 40, 0, 61}, // 369
        {0, 332, 412, 326, 40, 0, 130}, // 370
        {0, 433, 986, 213, 40, 0, 85}, // 371
        {0, 673, 1191, 163, 40, 0, 65}, // 372
        {0, 1644, 1314, 124, 40, 0, 50}, // 373
        {0, 632, 1027, 206, 40, 0, 82}, // 374
        {0, 546, 1150, 176, 40, 0, 70}, // 375
        {0, 1400, 1355, 110, 40, 0, 44}, // 376
        {0, 2, 1273, 140, 40, 0, 56}, // 377
        {0, 2, 330, 348, 40, 0, 139}, // 378
        {0, 1361, 371, 335, 40, 0, 134}, // 379
        {0, 1111, 1273, 132, 40, 0, 53}, // 380
        {0, 2, 1314, 126, 40, 0, 50}, // 381
    },
    { // fra
        {0, 813, 986, 158, 40, 0, 63}, // 0
        {0, 1749, 1232, 107, 40, 0, 43}, // 1
        {0, 813, 986, 158, 40, 0, 63}, // 2
        {0, 1749, 1232, 107, 40, 0, 43}, // 3
        {0, 2, 781, 220, 40, 0, 88}, // 4
        {0, 2, 822, 209, 40, 0, 84}, // 5
        {0, 138, 1150, 133, 40, 0, 53}, // 6
        {0, 2, 617, 256, 40, 0, 102}, // 7
        {0, 1767, 43, 278, 40, 0, 111}, // 8
        {0, 2, 535, 272, 40, 0, 109}, // 9
        {0, 807, 1150, 130, 40, 0, 52}, // 10
        {0, 837, 822, 204, 40, 0, 82}, // 11
        {0, 756, 1191, 122, 40, 0, 49}, // 12
        {0, 1865, 822, 178, 40, 0, 71}, // 13
        {0, 1767, 43, 278, 40, 0, 111}, // 14
        {0, 2, 535, 272, 40, 0, 109}, // 15
        {0, 837, 822, 204, 40, 0, 82}, // 16
        {0, 1242, 658, 240, 40, 0, 96}, // 17
        {0, 337, 330, 328, 40, 0, 131}, // 18
        {0, 1937, 1109, 109, 40, 0, 44}, // 19
        {0, 224, 781, 220, 40, 0, 88}, // 20
        {0, 1301, 371, 317, 40, 0, 127}, // 21
        {0, 1562, 412, 305, 40, 0, 122}, // 22
        {0, 367, 207, 360, 40, 0, 144}, // 23
        {0, 541, 1150, 131, 40, 0, 52}, // 24
        {0, 2, 1109, 141, 40, 0, 56}, // 25
        {0, 775, 617, 254, 40, 0, 102}, // 26
        {0, 1900, 2, 144, 40, 0, 58}, // 27
        {0, 1825, 576, 221, 40, 0, 88}, // 28
        {0, 1375, 740, 222, 40, 0, 89}, // 29
        {0, 2, 494, 289, 40, 0, 116}, // 30
        {0, 525, 576, 258, 40, 0, 103}, // 31
        {0, 1257, 1109, 134, 40, 0, 54}, // 32
        {0, 851, 945, 165, 40, 0, 66}, // 33
        {0, 603, 863, 194, 40, 0, 78}, // 34
        {0, 381, 1191, 123, 40, 0, 49}, // 35
        {0, 1749, 1232, 107, 40, 0, 43}, // 36
        {0, 923, 740, 224, 40, 0, 90}, // 37
        {0, 1908, 699, 137, 40, 0, 55}, // 38
        {0, 2, 1027, 156, 40, 0, 62}, // 39
        {0, 1953, 863, 92, 40, 0, 37}, // 40
        {0, 1074, 1232, 112, 40, 0, 45}, // 41
        {0, 1929, 986, 116, 40, 0, 46}, // 42
        {0, 1766, 863, 185, 40, 0, 74}, // 43
        {0, 264, 576, 259, 40, 0, 104}, // 44
        {0, 2, 1232, 121, 40, 0, 48}, // 45
        {0, 2, 1314, 94, 40, 0, 38}, // 46
        {0, 380, 1314, 86, 40, 0, 34}, // 47
        {0, 1335, 1150, 128, 40, 0, 51}, // 48
        {0, 424, 84, 409, 40, 0, 164}, // 49
        {0, 706, 248, 346, 40, 0, 138}, // 50
        {0, 2, 535, 272, 40, 0, 109}, // 51
        {0, 1965, 781, 80, 40, 0, 32}, // 52
        {0, 939, 1150, 130, 40, 0, 52}, // 53
        {0, 1965, 1232, 79, 40, 0, 32}, // 54
        {0, 204, 863, 198, 40, 0, 79}, // 55
        {0, 1965, 1232, 79, 40, 0, 32}, // 56
        {0, 1149, 740, 224, 40, 0, 90}, // 57
        {0, 2, 289, 343, 40, 0, 137}, // 58
        {0, 729, 207, 359, 40, 0, 144}, // 59
        {0, 429, 1109, 137, 40, 0, 55}, // 60
        {0, 1968, 658, 78, 40, 0, 31}, // 61
        {0, 1620, 371, 316, 40, 0, 126}, // 62
        {0, 2, 453, 303, 40, 0, 121}, // 63
        {0, 1043, 822, 204, 40, 0, 82}, // 64
        {0, 568, 1109, 137, 40, 0, 55}, // 65
        {}, // 66
        {}, // 67
        {0, 1936, 125, 110, 40, 0, 44}, // 68
        {0, 880, 1191, 122, 40, 0, 49}, // 69
        {0, 1519, 945, 164, 40, 0, 66}, // 70
        {0, 260, 617, 256, 40, 0, 102}, // 71
        {0, 1098, 1027, 151, 40, 0, 60}, // 72
        {0, 1168, 125, 382, 40, 0, 153}, // 73
        {0, 318, 1027, 154, 40, 0, 62}, // 74
        {0, 813, 986, 158, 40, 0, 63}, // 75
        {0, 1749, 1232, 107, 40, 0, 43}, // 76
        {0, 166, 986, 160, 40, 0, 64}, // 77
        {0, 243, 699, 238, 40, 0, 95}, // 78
        {0, 785, 576, 258, 40, 0, 103}, // 79
        {0, 1936, 125, 110, 40, 0, 44}, // 80
        {0, 880, 1191, 122, 40, 0, 49}, // 81
        {0, 1615, 535, 261, 40, 0, 104}, // 82
        {0, 1031, 617, 254, 40, 0, 102}, // 83
        {0, 1210, 453, 294, 40, 0, 118}, // 84
        {0, 518, 617, 255, 40, 0, 102}, // 85
        {0, 658, 371, 321, 40, 0, 128}, // 86
        {0, 923, 740, 224, 40, 0, 90}, // 87
        {0, 1045, 576, 258, 40, 0, 103}, // 88
        {0, 1484, 658, 240, 40, 0, 96}, // 89
        {0, 1438, 699, 233, 40, 0, 93}, // 90
        {0, 813, 986, 158, 40, 0, 63}, // 91
        {0, 1749, 1232, 107, 40, 0, 43}, // 92
        {0, 1327, 330, 327, 40, 0, 131}, // 93
        {0, 355, 248, 349, 40, 0, 140}, // 94
        {0, 667, 330, 328, 40, 0, 131}, // 95
        {0, 1704, 289, 333, 40, 0, 133}, // 96
        {0, 2, 330, 333, 40, 0, 133}, // 97
        {0, 707, 1109, 136, 40, 0, 54}, // 98
        {0, 2, 371, 326, 40, 0, 130}, // 99
        {0, 813, 986, 158, 40, 0, 63}, // 100
        {0, 1749, 1232, 107, 40, 0, 43}, // 101
        {0, 629, 412, 310, 40, 0, 124}, // 102
        {0, 695, 740, 226, 40, 0, 90}, // 103
        {0, 346, 945, 167, 40, 0, 67}, // 104
        {0, 1878, 535, 168, 40, 0, 67}, // 105
        {0, 688, 289, 338, 40, 0, 135}, // 106
        {0, 1081, 904, 172, 40, 0, 69}, // 107
        {0, 609, 1068, 148, 40, 0, 59}, // 108
        {0, 243, 699, 238, 40, 0, 95}, // 109
        {0, 1936, 125, 110, 40, 0, 44}, // 110
        {0, 880, 1191, 122, 40, 0, 49}, // 111
        {0, 785, 576, 258, 40, 0, 103}, // 112
        {0, 658, 371, 321, 40, 0, 128}, // 113
        {0, 923, 740, 224, 40, 0, 90}, // 114
        {0, 1539, 781, 211, 40, 0, 84}, // 115
        {0, 483, 699, 238, 40, 0, 95}, // 116
        {0, 1599, 740, 221, 40, 0, 88}, // 117
        {0, 166, 986, 160, 40, 0, 64}, // 118
        {0, 1992, 494, 50, 40, 0, 20}, // 119
        {0, 723, 699, 238, 40, 0, 95}, // 120
        {0, 1673, 699, 233, 40, 0, 93}, // 121
        {0, 293, 494, 288, 40, 0, 115}, // 122
        {0, 2, 1273, 104, 40, 0, 42}, // 123
        {0, 1249, 822, 204, 40, 0, 82}, // 124
        {0, 813, 986, 158, 40, 0, 63}, // 125
        {0, 1749, 1232, 107, 40, 0, 43}, // 126
        {0, 1157, 494, 281, 40, 0, 112}, // 127
        {0, 307, 453, 301, 40, 0, 120}, // 128
        {0, 813, 986, 158, 40, 0, 63}, // 129
        {0, 1749, 1232, 107, 40, 0, 43}, // 130
        {0, 1251, 1027, 151, 40, 0, 60}, // 131
        {0, 658, 371, 321, 40, 0, 128}, // 132
        {0, 997, 330, 328, 40, 0, 131}, // 133
        {0, 923, 740, 224, 40, 0, 90}, // 134
        {0, 1000, 1314, 60, 40, 0, 24}, // 135
        {0, 629, 1314, 74, 40, 0, 30}, // 136
        {0, 1528, 1232, 109, 40, 0, 44}, // 137
        {0, 1071, 1150, 130, 40, 0, 52}, // 138
        {0, 1293, 986, 157, 40, 0, 63}, // 139
        {0, 1996, 1191, 46, 40, 0, 18}, // 140
        {0, 1685, 945, 163, 40, 0, 65}, // 141
        {0, 759, 1068, 148, 40, 0, 59}, // 142
        {0, 515, 945, 166, 40, 0, 66}, // 143
        {0, 1404, 1027, 151, 40, 0, 60}, // 144
        {0, 1018, 945, 165, 40, 0, 66}, // 145
        {0, 1710, 1027, 150, 40, 0, 60}, // 146
        {0, 1185, 945, 165, 40, 0, 66}, // 147
        {0, 1862, 1027, 150, 40, 0, 60}, // 148
        {0, 1393, 1109, 134, 40, 0, 54}, // 149
        {0, 1465, 1150, 127, 40, 0, 51}, // 150
        {0, 1529, 1109, 134, 40, 0, 54}, // 151
        {0, 1594, 1150, 127, 40, 0, 51}, // 152
        {0, 273, 1150, 132, 40, 0, 53}, // 153
        {0, 2, 1191, 125, 40, 0, 50}, // 154
        {0, 1188, 1232, 112, 40, 0, 45}, // 155
        {0, 108, 1273, 104, 40, 0, 42}, // 156
        {0, 1302, 1232, 112, 40, 0, 45}, // 157
        {0, 214, 1273, 104, 40, 0, 42}, // 158
        {0, 1416, 1232, 110, 40, 0, 44}, // 159
        {0, 744, 1273, 103, 40, 0, 41}, // 160
        {0, 1305, 576, 258, 40, 0, 103}, // 161
        {0, 474, 1027, 154, 40, 0, 62}, // 162
        {0, 1452, 986, 157, 40, 0, 63}, // 163
        {0, 160, 1027, 156, 40, 0, 62}, // 164
        {0, 1611, 986, 157, 40, 0, 63}, // 165
        {0, 973, 986, 158, 40, 0, 63}, // 166
        {0, 1770, 986, 157, 40, 0, 63}, // 167
        {0, 1985, 330, 61, 40, 0, 24}, // 168
        {0, 145, 1109, 141, 40, 0, 56}, // 169
        {0, 1938, 371, 108, 40, 0, 43}, // 170
        {0, 1776, 904, 170, 40, 0, 68}, // 171
        {0, 369, 1232, 118, 40, 0, 47}, // 172
        {0, 890, 781, 216, 40, 0, 86}, // 173
        {0, 489, 1232, 118, 40, 0, 47}, // 174
        {0, 506, 1191, 123, 40, 0, 49}, // 175
        {0, 1352, 945, 165, 40, 0, 66}, // 176
        {0, 729, 904, 174, 40, 0, 70}, // 177
        {0, 905, 904, 174, 40, 0, 70}, // 178
        {0, 1074, 1232, 112, 40, 0, 45}, // 179
        {0, 1477, 1273, 100, 40, 0, 40}, // 180
        {0, 320, 1273, 104, 40, 0, 42}, // 181
        {0, 1579, 1273, 97, 40, 0, 39}, // 182
        {0, 194, 1314, 92, 40, 0, 37}, // 183
        {0, 1948, 904, 98, 40, 0, 39}, // 184
        {0, 849, 1273, 103, 40, 0, 41}, // 185
        {0, 1374, 1273, 101, 40, 0, 40}, // 186
        {0, 426, 1273, 104, 40, 0, 42}, // 187
        {0, 954, 1273, 103, 40, 0, 41}, // 188
        {0, 1059, 1273, 103, 40, 0, 41}, // 189
        {0, 532, 1273, 104, 40, 0, 42}, // 190
        {0, 638, 1273, 104, 40, 0, 42}, // 191
        {0, 1858, 1232, 105, 40, 0, 42}, // 192
        {0, 1164, 1273, 103, 40, 0, 41}, // 193
        {0, 1269, 1273, 103, 40, 0, 41}, // 194
        {0, 466, 740, 227, 40, 0, 91}, // 195
        {0, 629, 1314, 74, 40, 0, 30}, // 196
        {0, 1000, 1314, 60, 40, 0, 24}, // 197
        {0, 1900, 2, 144, 40, 0, 58}, // 198
        {0, 652, 986, 159, 40, 0, 64}, // 199
        {0, 1059, 1068, 144, 40, 0, 58}, // 200
        {0, 2, 863, 200, 40, 0, 80}, // 201
        {0, 372, 904, 178, 40, 0, 71}, // 202
        {0, 98, 1314, 94, 40, 0, 38}, // 203
        {0, 1723, 1150, 127, 40, 0, 51}, // 204
        {0, 845, 1109, 136, 40, 0, 54}, // 205
        {0, 1557, 1027, 151, 40, 0, 60}, // 206
        {0, 781, 1314, 72, 40, 0, 29}, // 207
        {0, 2, 1068, 150, 40, 0, 60}, // 208
        {0, 1351, 1068, 143, 40, 0, 57}, // 209
        {0, 1930, 1068, 113, 40, 0, 45}, // 210
        {0, 552, 1314, 75, 40, 0, 30}, // 211
        {0, 1803, 207, 242, 40, 0, 97}, // 212
        {0, 1726, 658, 240, 40, 0, 96}, // 213
        {0, 1748, 248, 296, 40, 0, 118}, // 214
        {0, 236, 740, 228, 40, 0, 91}, // 215
        {0, 1203, 1150, 130, 40, 0, 52}, // 216
        {0, 1985, 330, 61, 40, 0, 24}, // 217
        {0, 328, 986, 160, 40, 0, 64}, // 218
        {0, 1850, 945, 162, 40, 0, 65}, // 219
        {0, 489, 1232, 118, 40, 0, 47}, // 220
        {0, 423, 822, 205, 40, 0, 82}, // 221
        {0, 98, 1314, 94, 40, 0, 38}, // 222
        {0, 552, 1314, 75, 40, 0, 30}, // 223
        {0, 288, 1314, 90, 40, 0, 36}, // 224
        {0, 1665, 1109, 134, 40, 0, 54}, // 225
        {0, 1801, 1109, 134, 40, 0, 54}, // 226
        {0, 983, 1109, 135, 40, 0, 54}, // 227
        {0, 2, 1150, 134, 40, 0, 54}, // 228
        {0, 1120, 1109, 135, 40, 0, 54}, // 229
        {0, 2, 904, 184, 40, 0, 74}, // 230
        {0, 1255, 904, 172, 40, 0, 69}, // 231
        {0, 1133, 986, 158, 40, 0, 63}, // 232
        {0, 729, 1232, 113, 40, 0, 45}, // 233
        {0, 1108, 781, 214, 40, 0, 86}, // 234
        {0, 1639, 1232, 108, 40, 0, 43}, // 235
        {0, 629, 412, 310, 40, 0, 124}, // 236
        {0, 630, 822, 205, 40, 0, 82}, // 237
        {0, 928, 1314, 70, 40, 0, 28}, // 238
        {0, 1786, 1068, 142, 40, 0, 57}, // 239
        {0, 1528, 1232, 109, 40, 0, 44}, // 240
        {0, 129, 1191, 124, 40, 0, 50}, // 241
        {0, 1878, 535, 168, 40, 0, 67}, // 242
        {0, 1878, 535, 168, 40, 0, 67}, // 243
        {0, 346, 945, 167, 40, 0, 67}, // 244
        {0, 1661, 822, 202, 40, 0, 81}, // 245
        {0, 1776, 1273, 95, 40, 0, 38}, // 246
        {0, 683, 945, 166, 40, 0, 66}, // 247
        {0, 1429, 904, 172, 40, 0, 69}, // 248
        {0, 705, 1314, 74, 40, 0, 30}, // 249
        {0, 799, 863, 193, 40, 0, 77}, // 250
        {0, 844, 1232, 113, 40, 0, 45}, // 251
        {0, 1970, 1273, 76, 40, 0, 30}, // 252
        {0, 1205, 1068, 144, 40, 0, 58}, // 253
        {0, 1440, 494, 274, 40, 0, 110}, // 254
        {0, 1074, 1232, 112, 40, 0, 45}, // 255
        {0, 629, 1314, 74, 40, 0, 30}, // 256
        {0, 1000, 1314, 60, 40, 0, 24}, // 257
        {0, 288, 1109, 139, 40, 0, 56}, // 258
        {0, 1822, 740, 221, 40, 0, 88}, // 259
        {0, 2, 658, 250, 40, 0, 100}, // 260
        {0, 276, 535, 271, 40, 0, 108}, // 261
        {0, 446, 781, 220, 40, 0, 88}, // 262
        {0, 835, 84, 407, 40, 0, 163}, // 263
        {0, 913, 453, 295, 40, 0, 118}, // 264
        {0, 1054, 248, 346, 40, 0, 138}, // 265
        {0, 2, 576, 260, 40, 0, 104}, // 266
        {0, 630, 1027, 154, 40, 0, 62}, // 267
        {0, 786, 1027, 154, 40, 0, 62}, // 268
        {0, 942, 1027, 154, 40, 0, 62}, // 269
        {0, 1603, 904, 171, 40, 0, 68}, // 270
        {0, 909, 1068, 148, 40, 0, 59}, // 271
        {0, 458, 1068, 149, 40, 0, 60}, // 272
        {0, 154, 1068, 150, 40, 0, 60}, // 273
        {0, 306, 1068, 150, 40, 0, 60}, // 274
        {0, 994, 863, 193, 40, 0, 77}, // 275
        {0, 248, 1232, 119, 40, 0, 48}, // 276
        {0, 1004, 1191, 122, 40, 0, 49}, // 277
        {0, 125, 1232, 121, 40, 0, 48}, // 278
        {0, 1128, 1191, 122, 40, 0, 49}, // 279
        {0, 1252, 1191, 122, 40, 0, 49}, // 280
        {0, 1376, 1191, 122, 40, 0, 49}, // 281
        {0, 631, 1191, 123, 40, 0, 49}, // 282
        {0, 1500, 1191, 122, 40, 0, 49}, // 283
        {0, 1624, 1191, 122, 40, 0, 49}, // 284
        {0, 1748, 1191, 122, 40, 0, 49}, // 285
        {0, 959, 1232, 113, 40, 0, 45}, // 286
        {0, 347, 289, 339, 40, 0, 136}, // 287
        {0, 1402, 248, 344, 40, 0, 138}, // 288
        {0, 609, 1068, 148, 40, 0, 59}, // 289
        {0, 1455, 822, 204, 40, 0, 82}, // 290
        {0, 1799, 617, 242, 40, 0, 97}, // 291
        {0, 188, 904, 182, 40, 0, 73}, // 292
        {0, 1287, 617, 254, 40, 0, 102}, // 293
        {0, 393, 125, 386, 40, 0, 154}, // 294
        {0, 819, 535, 265, 40, 0, 106}, // 295
        {0, 872, 494, 283, 40, 0, 113}, // 296
        {0, 754, 658, 242, 40, 0, 97}, // 297
        {0, 2, 699, 239, 40, 0, 96}, // 298
        {0, 1253, 412, 307, 40, 0, 123}, // 299
        {0, 2, 2, 947, 40, 0, 320}, // 300
        {0, 2, 43, 452, 40, 0, 181}, // 301
        {0, 2, 84, 420, 40, 0, 168}, // 302
        {0, 951, 2, 479, 40, 0, 192}, // 303
        {0, 900, 43, 436, 40, 0, 174}, // 304
        {0, 1338, 43, 427, 40, 0, 171}, // 305
        {0, 380, 166, 368, 40, 0, 147}, // 306
        {0, 1351, 535, 262, 40, 0, 105}, // 307
        {0, 1244, 84, 392, 40, 0, 157}, // 308
        {0, 1656, 330, 327, 40, 0, 131}, // 309
        {0, 2, 166, 376, 40, 0, 150}, // 310
        {0, 963, 699, 236, 40, 0, 94}, // 311
        {0, 330, 371, 326, 40, 0, 130}, // 312
        {0, 316, 412, 311, 40, 0, 124}, // 313
        {0, 1368, 289, 334, 40, 0, 134}, // 314
        {0, 781, 125, 385, 40, 0, 154}, // 315
        {0, 1090, 207, 356, 40, 0, 142}, // 316
        {0, 1552, 125, 382, 40, 0, 153}, // 317
        {0, 456, 43, 442, 40, 0, 177}, // 318
        {0, 1638, 84, 391, 40, 0, 156}, // 319
        {0, 2, 248, 351, 40, 0, 140}, // 320
        {0, 1448, 207, 353, 40, 0, 141}, // 321
        {0, 1384, 863, 192, 40, 0, 77}, // 322
        {0, 1489, 166, 364, 40, 0, 146}, // 323
        {0, 1120, 166, 367, 40, 0, 147}, // 324
        {0, 1872, 1191, 122, 40, 0, 49}, // 325
        {0, 941, 412, 310, 40, 0, 124}, // 326
        {0, 1825, 576, 221, 40, 0, 88}, // 327
        {0, 2, 945, 170, 40, 0, 68}, // 328
        {0, 1565, 576, 258, 40, 0, 103}, // 329
        {0, 851, 945, 165, 40, 0, 66}, // 330
        {0, 1257, 1109, 134, 40, 0, 54}, // 331
        {0, 603, 863, 194, 40, 0, 78}, // 332
        {0, 668, 781, 220, 40, 0, 88}, // 333
        {0, 490, 986, 160, 40, 0, 64}, // 334
        {0, 2, 986, 162, 40, 0, 65}, // 335
        {0, 1432, 2, 466, 40, 0, 186}, // 336
        {0, 583, 494, 287, 40, 0, 115}, // 337
        {0, 552, 904, 175, 40, 0, 70}, // 338
        {0, 1565, 576, 258, 40, 0, 103}, // 339
        {0, 254, 658, 248, 40, 0, 99}, // 340
        {0, 1324, 781, 213, 40, 0, 85}, // 341
        {0, 1752, 781, 211, 40, 0, 84}, // 342
        {0, 603, 863, 194, 40, 0, 78}, // 343
        {0, 504, 658, 248, 40, 0, 99}, // 344
        {0, 610, 453, 301, 40, 0, 120}, // 345
        {0, 668, 781, 220, 40, 0, 88}, // 346
        {0, 2, 412, 312, 40, 0, 125}, // 347
        {0, 1028, 289, 338, 40, 0, 135}, // 348
        {0, 1678, 1273, 96, 40, 0, 38}, // 349
        {0, 1506, 453, 291, 40, 0, 116}, // 350
        {0, 1869, 412, 176, 40, 0, 70}, // 351
        {0, 1873, 1273, 95, 40, 0, 38}, // 352
        {0, 674, 1150, 131, 40, 0, 52}, // 353
        {0, 1201, 699, 235, 40, 0, 94}, // 354
        {0, 1716, 494, 274, 40, 0, 110}, // 355
        {0, 1799, 453, 244, 40, 0, 98}, // 356
        {0, 1578, 863, 186, 40, 0, 74}, // 357
        {0, 255, 1191, 124, 40, 0, 50}, // 358
        {0, 1980, 1150, 62, 40, 0, 25}, // 359
        {0, 1855, 166, 191, 40, 0, 76}, // 360
        {0, 468, 1314, 82, 40, 0, 33}, // 361
        {0, 609, 1232, 118, 40, 0, 47}, // 362
        {0, 213, 822, 208, 40, 0, 83}, // 363
        {0, 855, 1314, 71, 40, 0, 28}, // 364
        {0, 549, 535, 268, 40, 0, 107}, // 365
        {0, 1189, 863, 193, 40, 0, 77}, // 366
        {0, 1496, 1068, 143, 40, 0, 57}, // 367
        {0, 2, 740, 232, 40, 0, 93}, // 368
        {0, 1641, 1068, 143, 40, 0, 57}, // 369
        {0, 2, 125, 389, 40, 0, 156}, // 370
        {0, 1086, 535, 263, 40, 0, 105}, // 371
        {0, 1825, 576, 221, 40, 0, 88}, // 372
        {0, 981, 371, 318, 40, 0, 127}, // 373
        {0, 404, 863, 197, 40, 0, 79}, // 374
        {0, 998, 658, 242, 40, 0, 97}, // 375
        {0, 1543, 617, 254, 40, 0, 102}, // 376
        {0, 174, 945, 170, 40, 0, 68}, // 377
        {0, 2, 207, 363, 40, 0, 145}, // 378
        {0, 750, 166, 368, 40, 0, 147}, // 379
        {0, 407, 1150, 132, 40, 0, 53}, // 380
        {0, 1852, 1150, 126, 40, 0, 50}, // 381
    },
    { // spa
        {0, 1861, 494, 183, 40, 0, 73}, // 0
        {0, 747, 1273, 100, 40, 0, 40}, // 1
        {0, 1861, 494, 183, 40, 0, 73}, // 2
        {0, 747, 1273, 100, 40, 0, 40}, // 3
        {0, 785, 1068, 153, 40, 0, 61}, // 4
        {0, 1196, 699, 235, 40, 0, 94}, // 5
        {0, 2, 1027, 162, 40, 0, 65}, // 6
        {0, 720, 699, 236, 40, 0, 94}, // 7
        {0, 1757, 43, 288, 40, 0, 115}, // 8
        {0, 1131, 412, 278, 40, 0, 111}, // 9
        {0, 249, 658, 244, 40, 0, 98}, // 10
        {0, 1771, 576, 248, 40, 0, 99}, // 11
        {0, 536, 1191, 130, 40, 0, 52}, // 12
        {0, 510, 576, 251, 40, 0, 100}, // 13
        {0, 1757, 43, 288, 40, 0, 115}, // 14
        {0, 1131, 412, 278, 40, 0, 111}, // 15
        {0, 1771, 576, 248, 40, 0, 99}, // 16
        {0, 763, 576, 250, 40, 0, 100}, // 17
        {0, 570, 945, 183, 40, 0, 73}, // 18
        {0, 1937, 1109, 109, 40, 0, 44}, // 19
        {0, 1343, 781, 216, 40, 0, 86}, // 20
        {0, 280, 453, 271, 40, 0, 108}, // 21
        {0, 904, 371, 295, 40, 0, 118}, // 22
        {0, 304, 371, 298, 40, 0, 119}, // 23
        {0, 270, 1191, 131, 40, 0, 52}, // 24
        {0, 290, 1150, 141, 40, 0, 56}, // 25
        {0, 1691, 412, 276, 40, 0, 110}, // 26
        {0, 864, 986, 168, 40, 0, 67}, // 27
        {0, 2, 617, 248, 40, 0, 99}, // 28
        {0, 1863, 1068, 149, 40, 0, 60}, // 29
        {0, 309, 330, 302, 40, 0, 121}, // 30
        {0, 1753, 248, 286, 40, 0, 114}, // 31
        {0, 1463, 207, 356, 40, 0, 142}, // 32
        {0, 1347, 289, 306, 40, 0, 122}, // 33
        {0, 252, 617, 248, 40, 0, 99}, // 34
        {0, 1441, 863, 197, 40, 0, 79}, // 35
        {0, 747, 1273, 100, 40, 0, 40}, // 36
        {0, 1821, 207, 224, 40, 0, 90}, // 37
        {0, 906, 1109, 147, 40, 0, 59}, // 38
        {0, 1907, 699, 138, 40, 0, 55}, // 39
        {0, 1969, 412, 76, 40, 0, 30}, // 40
        {0, 1442, 1232, 112, 40, 0, 45}, // 41
        {0, 872, 1314, 90, 40, 0, 36}, // 42
        {0, 656, 1027, 157, 40, 0, 63}, // 43
        {0, 420, 863, 206, 40, 0, 82}, // 44
        {0, 1981, 1150, 65, 40, 0, 26}, // 45
        {0, 1406, 1314, 72, 40, 0, 29}, // 46
        {0, 1699, 1314, 67, 40, 0, 27}, // 47
        {0, 1480, 1314, 72, 40, 0, 29}, // 48
        {0, 1297, 535, 252, 40, 0, 101}, // 49
        {0, 1756, 904, 189, 40, 0, 76}, // 50
        {0, 1131, 412, 278, 40, 0, 111}, // 51
        {0, 113, 1273, 108, 40, 0, 43}, // 52
        {0, 681, 781, 220, 40, 0, 88}, // 53
        {0, 1689, 1191, 123, 40, 0, 49}, // 54
        {0, 458, 781, 221, 40, 0, 88}, // 55
        {0, 1689, 1191, 123, 40, 0, 49}, // 56
        {0, 2, 330, 305, 40, 0, 122}, // 57
        {0, 604, 371, 298, 40, 0, 119}, // 58
        {0, 285, 412, 280, 40, 0, 112}, // 59
        {0, 1327, 1232, 113, 40, 0, 45}, // 60
        {0, 1964, 1273, 78, 40, 0, 31}, // 61
        {0, 2, 945, 188, 40, 0, 75}, // 62
        {0, 2, 863, 207, 40, 0, 83}, // 63
        {0, 1551, 535, 252, 40, 0, 101}, // 64
        {0, 860, 1232, 116, 40, 0, 46}, // 65
        {}, // 66
        {}, // 67
        {0, 374, 1232, 120, 40, 0, 48}, // 68
        {0, 331, 1273, 105, 40, 0, 42}, // 69
        {0, 176, 986, 171, 40, 0, 68}, // 70
        {0, 2, 535, 258, 40, 0, 103}, // 71
        {0, 1311, 1191, 124, 40, 0, 50}, // 72
        {0, 2, 1273, 109, 40, 0, 44}, // 73
        {0, 1002, 617, 246, 40, 0, 98}, // 74
        {0, 1861, 494, 183, 40, 0, 73}, // 75
        {0, 1330, 1314, 74, 40, 0, 30}, // 76
        {0, 940, 1068, 153, 40, 0, 61}, // 77
        {0, 199, 904, 194, 40, 0, 78}, // 78
        {0, 1118, 945, 178, 40, 0, 71}, // 79
        {0, 374, 1232, 120, 40, 0, 48}, // 80
        {0, 331, 1273, 105, 40, 0, 42}, // 81
        {0, 947, 740, 230, 40, 0, 92}, // 82
        {0, 1250, 617, 246, 40, 0, 98}, // 83
        {0, 1641, 740, 228, 40, 0, 91}, // 84
        {0, 1441, 863, 197, 40, 0, 79}, // 85
        {0, 1498, 617, 246, 40, 0, 98}, // 86
        {0, 1821, 207, 224, 40, 0, 90}, // 87
        {0, 1771, 371, 272, 40, 0, 109}, // 88
        {0, 495, 658, 244, 40, 0, 98}, // 89
        {0, 553, 453, 270, 40, 0, 108}, // 90
        {0, 1861, 494, 183, 40, 0, 73}, // 91
        {0, 747, 1273, 100, 40, 0, 40}, // 92
        {0, 242, 699, 237, 40, 0, 95}, // 93
        {0, 2, 576, 252, 40, 0, 101}, // 94
        {0, 1805, 535, 239, 40, 0, 96}, // 95
        {0, 1640, 863, 197, 40, 0, 79}, // 96
        {0, 2, 453, 276, 40, 0, 110}, // 97
        {0, 1073, 494, 261, 40, 0, 104}, // 98
        {0, 835, 863, 203, 40, 0, 81}, // 99
        {0, 1861, 494, 183, 40, 0, 73}, // 100
        {0, 747, 1273, 100, 40, 0, 40}, // 101
        {0, 1522, 330, 300, 40, 0, 120}, // 102
        {0, 239, 740, 234, 40, 0, 94}, // 103
        {0, 2, 658, 245, 40, 0, 98}, // 104
        {0, 2, 371, 300, 40, 0, 120}, // 105
        {0, 1231, 658, 239, 40, 0, 96}, // 106
        {0, 256, 576, 252, 40, 0, 101}, // 107
        {0, 1336, 494, 261, 40, 0, 104}, // 108
        {0, 199, 904, 194, 40, 0, 78}, // 109
        {0, 374, 1232, 120, 40, 0, 48}, // 110
        {0, 331, 1273, 105, 40, 0, 42}, // 111
        {0, 1118, 945, 178, 40, 0, 71}, // 112
        {0, 1498, 617, 246, 40, 0, 98}, // 113
        {0, 1821, 207, 224, 40, 0, 90}, // 114
        {0, 860, 822, 209, 40, 0, 84}, // 115
        {0, 2, 781, 226, 40, 0, 90}, // 116
        {0, 1003, 1150, 138, 40, 0, 55}, // 117
        {0, 940, 1068, 153, 40, 0, 61}, // 118
        {0, 964, 1314, 90, 40, 0, 36}, // 119
        {0, 2, 699, 238, 40, 0, 95}, // 120
        {0, 1015, 576, 250, 40, 0, 100}, // 121
        {0, 825, 453, 270, 40, 0, 108}, // 122
        {0, 382, 945, 186, 40, 0, 74}, // 123
        {0, 787, 904, 193, 40, 0, 77}, // 124
        {0, 1861, 494, 183, 40, 0, 73}, // 125
        {0, 747, 1273, 100, 40, 0, 40}, // 126
        {0, 741, 658, 244, 40, 0, 98}, // 127
        {0, 781, 535, 256, 40, 0, 102}, // 128
        {0, 1861, 494, 183, 40, 0, 73}, // 129
        {0, 747, 1273, 100, 40, 0, 40}, // 130
        {0, 1558, 1068, 151, 40, 0, 60}, // 131
        {0, 1498, 617, 246, 40, 0, 98}, // 132
        {0, 285, 412, 280, 40, 0, 112}, // 133
        {0, 1821, 207, 224, 40, 0, 90}, // 134
        {0, 1997, 781, 37, 40, 0, 15}, // 135
        {0, 1985, 125, 46, 40, 0, 18}, // 136
        {0, 1057, 1191, 125, 40, 0, 50}, // 137
        {0, 668, 1191, 130, 40, 0, 52}, // 138
        {0, 522, 986, 169, 40, 0, 68}, // 139
        {0, 1994, 617, 46, 40, 0, 18}, // 140
        {0, 1204, 1109, 146, 40, 0, 58}, // 141
        {0, 166, 1027, 162, 40, 0, 65}, // 142
        {0, 2, 1109, 149, 40, 0, 60}, // 143
        {0, 1536, 986, 164, 40, 0, 66}, // 144
        {0, 606, 1109, 148, 40, 0, 59}, // 145
        {0, 1702, 986, 164, 40, 0, 66}, // 146
        {0, 756, 1109, 148, 40, 0, 59}, // 147
        {0, 1868, 986, 164, 40, 0, 66}, // 148
        {0, 2, 1232, 122, 40, 0, 49}, // 149
        {0, 1095, 1232, 114, 40, 0, 46}, // 150
        {0, 126, 1232, 122, 40, 0, 49}, // 151
        {0, 1211, 1232, 114, 40, 0, 46}, // 152
        {0, 496, 1232, 120, 40, 0, 48}, // 153
        {0, 1556, 1232, 112, 40, 0, 45}, // 154
        {0, 1947, 904, 99, 40, 0, 40}, // 155
        {0, 1954, 658, 92, 40, 0, 37}, // 156
        {0, 1563, 1273, 99, 40, 0, 40}, // 157
        {0, 778, 1314, 92, 40, 0, 37}, // 158
        {0, 2, 1314, 97, 40, 0, 39}, // 159
        {0, 1056, 1314, 90, 40, 0, 36}, // 160
        {0, 1241, 863, 198, 40, 0, 79}, // 161
        {0, 1843, 1150, 136, 40, 0, 54}, // 162
        {0, 1143, 1150, 138, 40, 0, 55}, // 163
        {0, 1283, 1150, 138, 40, 0, 55}, // 164
        {0, 1423, 1150, 138, 40, 0, 55}, // 165
        {0, 1907, 453, 139, 40, 0, 56}, // 166
        {0, 1563, 1150, 138, 40, 0, 55}, // 167
        {0, 683, 1314, 93, 40, 0, 37}, // 168
        {0, 1784, 1232, 111, 40, 0, 44}, // 169
        {0, 1897, 1232, 110, 40, 0, 44}, // 170
        {0, 1480, 1314, 72, 40, 0, 29}, // 171
        {0, 1055, 1109, 147, 40, 0, 59}, // 172
        {0, 1097, 453, 268, 40, 0, 107}, // 173
        {0, 719, 1150, 140, 40, 0, 56}, // 174
        {0, 297, 1314, 95, 40, 0, 38}, // 175
        {0, 223, 1273, 106, 40, 0, 42}, // 176
        {0, 978, 1232, 115, 40, 0, 46}, // 177
        {0, 494, 1027, 160, 40, 0, 64}, // 178
        {0, 1442, 1232, 112, 40, 0, 45}, // 179
        {0, 101, 1314, 96, 40, 0, 38}, // 180
        {0, 438, 1273, 101, 40, 0, 40}, // 181
        {0, 491, 1314, 94, 40, 0, 38}, // 182
        {0, 1148, 1314, 89, 40, 0, 36}, // 183
        {0, 587, 1314, 94, 40, 0, 38}, // 184
        {0, 849, 1273, 100, 40, 0, 40}, // 185
        {0, 1664, 1273, 98, 40, 0, 39}, // 186
        {0, 951, 1273, 100, 40, 0, 40}, // 187
        {0, 1053, 1273, 100, 40, 0, 40}, // 188
        {0, 1155, 1273, 100, 40, 0, 40}, // 189
        {0, 541, 1273, 101, 40, 0, 40}, // 190
        {0, 1257, 1273, 100, 40, 0, 40}, // 191
        {0, 644, 1273, 101, 40, 0, 40}, // 192
        {0, 1359, 1273, 100, 40, 0, 40}, // 193
        {0, 1461, 1273, 100, 40, 0, 40}, // 194
        {0, 473, 1068, 154, 40, 0, 62}, // 195
        {0, 1985, 125, 46, 40, 0, 18}, // 196
        {0, 1997, 781, 37, 40, 0, 15}, // 197
        {0, 1500, 1109, 145, 40, 0, 58}, // 198
        {0, 2, 822, 214, 40, 0, 86}, // 199
        {0, 1071, 822, 209, 40, 0, 84}, // 200
        {0, 807, 494, 264, 40, 0, 106}, // 201
        {0, 1746, 617, 246, 40, 0, 98}, // 202
        {0, 1918, 166, 127, 40, 0, 51}, // 203
        {0, 1670, 1232, 112, 40, 0, 45}, // 204
        {0, 618, 1232, 120, 40, 0, 48}, // 205
        {0, 1202, 986, 165, 40, 0, 66}, // 206
        {0, 1239, 1314, 89, 40, 0, 36}, // 207
        {0, 755, 945, 180, 40, 0, 72}, // 208
        {0, 1838, 945, 173, 40, 0, 69}, // 209
        {0, 1437, 1191, 124, 40, 0, 50}, // 210
        {0, 1764, 1273, 98, 40, 0, 39}, // 211
        {0, 1472, 658, 239, 40, 0, 96}, // 212
        {0, 1564, 904, 190, 40, 0, 76}, // 213
        {0, 1039, 535, 256, 40, 0, 102}, // 214
        {0, 1267, 576, 250, 40, 0, 100}, // 215
        {0, 153, 1109, 149, 40, 0, 60}, // 216
        {0, 683, 1314, 93, 40, 0, 37}, // 217
        {0, 304, 1109, 149, 40, 0, 60}, // 218
        {0, 1250, 1068, 152, 40, 0, 61}, // 219
        {0, 719, 1150, 140, 40, 0, 56}, // 220
        {0, 433, 822, 212, 40, 0, 85}, // 221
        {0, 1918, 166, 127, 40, 0, 51}, // 222
        {0, 1764, 1273, 98, 40, 0, 39}, // 223
        {0, 1939, 1191, 107, 40, 0, 43}, // 224
        {0, 861, 1150, 140, 40, 0, 56}, // 225
        {0, 433, 1150, 141, 40, 0, 56}, // 226
        {0, 2, 1150, 142, 40, 0, 57}, // 227
        {0, 146, 1150, 142, 40, 0, 57}, // 228
        {0, 800, 1191, 127, 40, 0, 51}, // 229
        {0, 1839, 863, 196, 40, 0, 78}, // 230
        {0, 2, 986, 172, 40, 0, 69}, // 231
        {0, 1561, 781, 216, 40, 0, 86}, // 232
        {0, 1282, 822, 208, 40, 0, 83}, // 233
        {0, 1519, 576, 250, 40, 0, 100}, // 234
        {0, 1960, 2, 86, 40, 0, 34}, // 235
        {0, 1522, 330, 300, 40, 0, 120}, // 236
        {0, 937, 945, 179, 40, 0, 72}, // 237
        {0, 1627, 1314, 70, 40, 0, 28}, // 238
        {0, 815, 1027, 157, 40, 0, 63}, // 239
        {0, 629, 1068, 154, 40, 0, 62}, // 240
        {0, 1814, 1191, 123, 40, 0, 49}, // 241
        {0, 250, 1232, 122, 40, 0, 49}, // 242
        {0, 2, 371, 300, 40, 0, 120}, // 243
        {0, 2, 658, 245, 40, 0, 98}, // 244
        {0, 395, 904, 194, 40, 0, 78}, // 245
        {0, 1703, 1150, 138, 40, 0, 55}, // 246
        {0, 2, 412, 281, 40, 0, 112}, // 247
        {0, 455, 1109, 149, 40, 0, 60}, // 248
        {0, 1184, 1191, 125, 40, 0, 50}, // 249
        {0, 1367, 453, 268, 40, 0, 107}, // 250
        {0, 1327, 1232, 113, 40, 0, 45}, // 251
        {0, 693, 986, 169, 40, 0, 68}, // 252
        {0, 1711, 1068, 150, 40, 0, 60}, // 253
        {0, 1404, 1068, 152, 40, 0, 61}, // 254
        {0, 1442, 1232, 112, 40, 0, 45}, // 255
        {0, 1985, 125, 46, 40, 0, 18}, // 256
        {0, 1997, 781, 37, 40, 0, 15}, // 257
        {0, 576, 1150, 141, 40, 0, 56}, // 258
        {0, 211, 863, 207, 40, 0, 83}, // 259
        {0, 192, 945, 188, 40, 0, 75}, // 260
        {0, 1124, 781, 217, 40, 0, 87}, // 261
        {0, 628, 863, 205, 40, 0, 82}, // 262
        {0, 1779, 781, 216, 40, 0, 86}, // 263
        {0, 1177, 904, 192, 40, 0, 77}, // 264
        {0, 684, 289, 337, 40, 0, 135}, // 265
        {0, 481, 699, 237, 40, 0, 95}, // 266
        {0, 1298, 945, 178, 40, 0, 71}, // 267
        {0, 1478, 945, 178, 40, 0, 71}, // 268
        {0, 1658, 945, 178, 40, 0, 71}, // 269
        {0, 2, 904, 195, 40, 0, 78}, // 270
        {0, 475, 740, 234, 40, 0, 94}, // 271
        {0, 711, 740, 234, 40, 0, 94}, // 272
        {0, 1433, 699, 235, 40, 0, 94}, // 273
        {0, 1670, 699, 235, 40, 0, 94}, // 274
        {0, 230, 781, 226, 40, 0, 90}, // 275
        {0, 1095, 1068, 153, 40, 0, 61}, // 276
        {0, 974, 1027, 156, 40, 0, 62}, // 277
        {0, 1606, 1027, 155, 40, 0, 62}, // 278
        {0, 1763, 1027, 155, 40, 0, 62}, // 279
        {0, 1132, 1027, 156, 40, 0, 62}, // 280
        {0, 1290, 1027, 156, 40, 0, 62}, // 281
        {0, 1448, 1027, 156, 40, 0, 62}, // 282
        {0, 2, 1068, 155, 40, 0, 62}, // 283
        {0, 159, 1068, 155, 40, 0, 62}, // 284
        {0, 316, 1068, 155, 40, 0, 62}, // 285
        {0, 1864, 1273, 98, 40, 0, 39}, // 286
        {0, 613, 330, 301, 40, 0, 120}, // 287
        {0, 1411, 412, 278, 40, 0, 111}, // 288
        {0, 1336, 494, 261, 40, 0, 104}, // 289
        {0, 357, 248, 352, 40, 0, 141}, // 290
        {0, 2, 1191, 132, 40, 0, 53}, // 291
        {0, 1492, 822, 208, 40, 0, 83}, // 292
        {0, 522, 535, 257, 40, 0, 103}, // 293
        {0, 1654, 84, 387, 40, 0, 155}, // 294
        {0, 540, 494, 265, 40, 0, 106}, // 295
        {0, 1201, 371, 283, 40, 0, 113}, // 296
        {0, 987, 658, 242, 40, 0, 97}, // 297
        {0, 1713, 658, 239, 40, 0, 96}, // 298
        {0, 388, 166, 382, 40, 0, 153}, // 299
        {0, 2, 2, 962, 40, 0, 320}, // 300
        {0, 966, 2, 498, 40, 0, 199}, // 301
        {0, 2, 43, 444, 40, 0, 178}, // 302
        {0, 1326, 43, 429, 40, 0, 172}, // 303
        {0, 448, 43, 437, 40, 0, 175}, // 304
        {0, 2, 125, 402, 40, 0, 161}, // 305
        {0, 2, 84, 420, 40, 0, 168}, // 306
        {0, 567, 412, 280, 40, 0, 112}, // 307
        {0, 916, 330, 301, 40, 0, 120}, // 308
        {0, 1100, 207, 361, 40, 0, 144}, // 309
        {0, 1599, 125, 384, 40, 0, 154}, // 310
        {0, 958, 699, 236, 40, 0, 94}, // 311
        {0, 272, 494, 266, 40, 0, 106}, // 312
        {0, 1411, 248, 340, 40, 0, 136}, // 313
        {0, 887, 43, 437, 40, 0, 175}, // 314
        {0, 840, 84, 405, 40, 0, 162}, // 315
        {0, 1466, 2, 492, 40, 0, 197}, // 316
        {0, 1538, 166, 378, 40, 0, 151}, // 317
        {0, 424, 84, 414, 40, 0, 166}, // 318
        {0, 1156, 166, 380, 40, 0, 152}, // 319
        {0, 810, 125, 398, 40, 0, 159}, // 320
        {0, 2, 166, 384, 40, 0, 154}, // 321
        {0, 903, 781, 219, 40, 0, 88}, // 322
        {0, 406, 125, 402, 40, 0, 161}, // 323
        {0, 1247, 84, 405, 40, 0, 162}, // 324
        {0, 262, 535, 258, 40, 0, 103}, // 325
        {0, 772, 166, 382, 40, 0, 153}, // 326
        {0, 2, 617, 248, 40, 0, 99}, // 327
        {0, 1179, 740, 229, 40, 0, 92}, // 328
        {0, 330, 1027, 162, 40, 0, 65}, // 329
        {0, 1369, 986, 165, 40, 0, 66}, // 330
        {0, 1912, 822, 134, 40, 0, 54}, // 331
        {0, 591, 904, 194, 40, 0, 78}, // 332
        {0, 1599, 494, 260, 40, 0, 104}, // 333
        {0, 349, 986, 171, 40, 0, 68}, // 334
        {0, 1871, 740, 174, 40, 0, 70}, // 335
        {0, 1023, 289, 322, 40, 0, 129}, // 336
        {0, 1062, 248, 347, 40, 0, 139}, // 337
        {0, 1824, 330, 222, 40, 0, 89}, // 338
        {0, 330, 1027, 162, 40, 0, 65}, // 339
        {0, 502, 617, 248, 40, 0, 99}, // 340
        {0, 218, 822, 213, 40, 0, 85}, // 341
        {0, 647, 822, 211, 40, 0, 84}, // 342
        {0, 591, 904, 194, 40, 0, 78}, // 343
        {0, 752, 617, 248, 40, 0, 99}, // 344
        {0, 1219, 330, 301, 40, 0, 120}, // 345
        {0, 1599, 494, 260, 40, 0, 104}, // 346
        {0, 1655, 289, 306, 40, 0, 122}, // 347
        {0, 1210, 125, 387, 40, 0, 155}, // 348
        {0, 199, 1314, 96, 40, 0, 38}, // 349
        {0, 2, 289, 340, 40, 0, 136}, // 350
        {0, 1352, 1109, 146, 40, 0, 58}, // 351
        {0, 394, 1314, 95, 40, 0, 38}, // 352
        {0, 403, 1191, 131, 40, 0, 52}, // 353
        {0, 1486, 371, 283, 40, 0, 113}, // 354
        {0, 1410, 740, 229, 40, 0, 92}, // 355
        {0, 849, 412, 280, 40, 0, 112}, // 356
        {0, 1034, 986, 166, 40, 0, 66}, // 357
        {0, 1563, 1191, 124, 40, 0, 50}, // 358
        {0, 1768, 1314, 62, 40, 0, 25}, // 359
        {0, 1371, 904, 191, 40, 0, 76}, // 360
        {0, 1963, 289, 82, 40, 0, 33}, // 361
        {0, 740, 1232, 118, 40, 0, 47}, // 362
        {0, 1702, 822, 208, 40, 0, 83}, // 363
        {0, 1554, 1314, 71, 40, 0, 28}, // 364
        {0, 1637, 453, 268, 40, 0, 107}, // 365
        {0, 982, 904, 193, 40, 0, 77}, // 366
        {0, 1647, 1109, 143, 40, 0, 57}, // 367
        {0, 2, 740, 235, 40, 0, 94}, // 368
        {0, 1792, 1109, 143, 40, 0, 57}, // 369
        {0, 711, 248, 349, 40, 0, 140}, // 370
        {0, 2, 494, 268, 40, 0, 107}, // 371
        {0, 2, 617, 248, 40, 0, 99}, // 372
        {0, 735, 207, 363, 40, 0, 145}, // 373
        {0, 1040, 863, 199, 40, 0, 80}, // 374
        {0, 2, 248, 353, 40, 0, 141}, // 375
        {0, 369, 207, 364, 40, 0, 146}, // 376
        {0, 1920, 1027, 126, 40, 0, 50}, // 377
        {0, 344, 289, 338, 40, 0, 135}, // 378
        {0, 2, 207, 365, 40, 0, 146}, // 379
        {0, 136, 1191, 132, 40, 0, 53}, // 380
        {0, 929, 1191, 126, 40, 0, 50}, // 381
    },
};
inline constexpr uint16_t x_0_161[] = {0, 14, 28, 41, 55, 68, 80, 92, 105, 118};
inline constexpr uint16_t x_0_293[] = {0, 11, 24, 38, 51, 73, 87, 101, 115};
inline constexpr uint16_t x_0_312[] = {0, 11, 23, 31, 38, 49, 66, 74, 93, 101, 111, 133, 144, 154, 161, 172};
inline constexpr uint16_t x_0_325[] = {0, 13, 26, 40, 49, 59, 70, 82, 104, 118, 132, 146};
inline constexpr uint16_t x_0_326[] = {0, 11, 23, 37, 50, 72, 85, 98, 112, 121, 131, 142, 154};
inline constexpr uint16_t x_0_327[] = {0, 13, 27, 41, 51, 61, 75, 97, 110, 122, 136, 150, 163, 177};
inline constexpr uint16_t x_0_328[] = {0, 12, 26, 48, 61, 72, 85, 97, 109};
inline constexpr uint16_t x_0_329[] = {0, 14, 25, 38, 51, 65, 78};
inline constexpr uint16_t x_0_330[] = {0, 10, 31, 43, 64, 78, 91};
inline constexpr uint16_t x_0_331[] = {0, 10, 31, 43, 63, 75};
inline constexpr uint16_t x_0_332[] = {0, 14, 27, 48, 60, 81, 95, 108};
inline constexpr uint16_t x_0_333[] = {0, 13, 26, 40, 54, 67, 89, 103, 116, 127, 140};
inline constexpr uint16_t x_0_334[] = {0, 10, 28, 40, 54, 76, 89, 101};
inline constexpr uint16_t x_0_335[] = {0, 10, 30, 42, 56, 78, 91, 103};
inline constexpr uint16_t x_0_336[] = {0, 12, 25, 38, 51, 72, 85, 97, 106, 111, 116};
inline constexpr uint16_t x_0_337[] = {0, 11, 23, 37, 50, 71, 83, 97, 119, 132, 143, 156, 168, 180};
inline constexpr uint16_t x_0_338[] = {0, 13, 26, 40, 62, 75, 86, 99, 111, 123};
inline constexpr uint16_t x_0_339[] = {0, 14, 25, 38, 51, 65, 78};
inline constexpr uint16_t x_0_340[] = {0, 10, 19, 31, 45, 58, 79, 91, 112, 126, 139};
inline constexpr uint16_t x_0_341[] = {0, 10, 31, 43, 63, 75, 94, 102, 114, 123, 131};
inline constexpr uint16_t x_0_342[] = {0, 14, 24, 35, 49, 68, 75, 85, 94, 103, 115, 123};
inline constexpr uint16_t x_0_343[] = {0, 14, 27, 48, 60, 81, 95, 108};
inline constexpr uint16_t x_0_344[] = {0, 12, 31, 38, 48, 57, 66, 78, 99, 111, 130, 142, 150};
inline constexpr uint16_t x_0_345[] = {0, 12, 31, 38, 48, 57, 66, 78, 99, 111, 130, 142, 151, 163, 175, 183};
inline constexpr uint16_t x_0_346[] = {0, 13, 26, 40, 54, 67, 89, 103, 116, 127, 140};
inline constexpr uint16_t x_0_347[] = {0, 13, 33, 45, 59, 72, 85, 99, 111, 124};
inline constexpr uint16_t x_0_348[] = {0, 13, 26, 40, 62, 76, 88, 100, 109, 119, 132, 145};
inline constexpr uint16_t x_0_349[] = {0, 14, 26, 39};
inline constexpr uint16_t x_0_350[] = {0, 11, 23, 37, 50, 71, 84, 97, 111, 133, 146, 157, 170, 182, 194};
inline constexpr uint16_t x_0_351[] = {0, 12, 25, 37, 48, 61};
inline constexpr uint16_t x_0_354[] = {0, 11, 24, 35, 48, 62, 84, 96, 107, 117, 130};
inline constexpr uint16_t x_0_368[] = {0, 13, 25, 38, 51, 73, 87, 101, 115, 128};
inline constexpr uint16_t x_0_369[] = {0, 14, 26, 37, 49, 62, 75};
inline constexpr uint16_t x_0_370[] = {0, 11, 21, 35, 48, 70, 81, 94, 106, 119, 133, 155, 165, 175};
inline constexpr uint16_t x_0_371[] = {0, 11, 23, 37, 50, 72, 85, 98, 110, 121, 133, 146, 160, 174};
inline constexpr uint16_t x_0_372[] = {0, 13, 27, 41, 51, 61, 75};
inline constexpr uint16_t x_0_373[] = {0, 13, 26, 39, 52, 66, 76, 87, 109, 120, 133, 144};
inline constexpr uint16_t x_0_374[] = {0, 14, 36, 50, 62, 73, 85, 98, 111};
inline constexpr uint16_t x_0_375[] = {0, 14, 26, 39, 49, 59, 73, 95, 109, 123, 132, 141, 154};
inline constexpr uint16_t x_0_376[] = {0, 13, 26, 40, 53, 66, 78, 91, 104, 126, 140, 153};
inline constexpr uint16_t x_0_377[] = {0, 14, 27, 36, 46, 68, 79, 92, 103};
inline constexpr uint16_t x_0_378[] = {0, 10, 20, 42, 56, 70, 82, 95, 117, 128, 141, 152, 165, 178};
inline constexpr uint16_t x_0_379[] = {0, 14, 27, 38, 51, 65, 87, 101, 113, 122, 132, 145};
inline constexpr uint16_t x_1_161[] = {0, 14, 28, 41, 55, 68, 80, 92, 105, 118};
inline constexpr uint16_t x_1_293[] = {0, 11, 24, 38, 51, 73, 87, 101, 115};
inline constexpr uint16_t x_1_294[] = {0, 14, 25, 34, 47, 69, 81, 94, 108, 122, 144, 155, 168, 182, 195};
inline constexpr uint16_t x_1_295[] = {0, 10, 19, 28, 41, 53, 75, 89, 103, 116, 130, 144};
inline constexpr uint16_t x_1_296[] = {0, 13, 34, 43, 54, 59, 67, 89, 103, 117, 130, 144, 158};
inline constexpr uint16_t x_1_297[] = {0, 14, 36, 50, 64, 77, 98, 112, 125, 137};
inline constexpr uint16_t x_1_298[] = {0, 14, 27, 41, 63, 77, 91, 104, 118, 132};
inline constexpr uint16_t x_1_299[] = {0, 14, 27, 41, 55, 77, 90, 112, 133, 146, 160, 170, 181};
inline constexpr uint16_t x_1_301[] = {0, 11, 22, 32, 53, 63, 68, 75, 86, 107, 119, 129, 137, 149, 159, 167, 189, 198, 206, 217, 227};
inline constexpr uint16_t x_1_302[] = {0, 12, 22, 34, 44, 51, 62, 78, 98, 120, 133, 144, 156, 174, 182, 201, 209, 219, 240, 250, 255, 262, 273};
inline constexpr uint16_t x_1_303[] = {0, 12, 22, 34, 44, 51, 62, 80, 102, 124, 136, 146, 154, 166, 176, 184, 206, 219, 230, 241, 252, 263, 271};
inline constexpr uint16_t x_1_304[] = {0, 12, 22, 34, 44, 51, 62, 79, 98, 110, 120, 141, 152, 161, 168, 176, 185, 204, 214, 221, 230, 237, 245, 255, 266, 276};
inline constexpr uint16_t x_1_305[] = {0, 12, 22, 34, 44, 51, 62, 80, 101, 111, 121, 128, 139, 149, 157, 164, 170, 190, 202, 213, 224};
inline constexpr uint16_t x_1_306[] = {0, 12, 22, 34, 44, 51, 62, 80, 99, 111, 121, 142, 155, 165, 176, 186, 197, 204, 223, 234, 243, 248};
inline constexpr uint16_t x_1_307[] = {0, 12, 22, 34, 44, 51, 62, 80, 102, 114, 122, 129, 135, 142, 163, 175, 183, 197, 203};
inline constexpr uint16_t x_1_308[] = {0, 12, 22, 34, 44, 51, 62, 79, 98, 110, 128, 136, 146, 165, 177, 188, 209, 217, 226, 237, 247};
inline constexpr uint16_t x_1_310[] = {0, 12, 22, 34, 44, 51, 62, 80, 101, 113, 122, 139, 147, 157, 178, 189, 200, 209, 216, 227};
inline constexpr uint16_t x_1_311[] = {0, 12, 22, 34, 44, 51, 62, 78, 87, 108, 120, 129, 134, 143, 153, 164, 174};
inline constexpr uint16_t x_1_312[] = {0, 11, 23, 31, 38, 49, 66, 74, 93, 101, 111, 133, 144, 154, 161, 172};
inline constexpr uint16_t x_1_313[] = {0, 12, 22, 34, 44, 51, 62, 78, 97, 107, 117, 124, 130, 150, 163, 183, 196, 206, 215, 228, 238, 246, 257};
inline constexpr uint16_t x_1_314[] = {0, 12, 22, 34, 44, 51, 62, 80, 102, 113, 122, 127, 143, 151, 170, 178, 188, 209, 220, 231, 242, 253, 260};
inline constexpr uint16_t x_1_316[] = {0, 12, 22, 34, 44, 51, 62, 80, 99, 111, 121, 142, 153, 165, 175, 186, 194, 205, 215, 226, 236, 248, 269, 280, 291};
inline constexpr uint16_t x_1_320[] = {0, 12, 22, 34, 44, 51, 62, 80, 99, 111, 121, 142, 154, 165, 173, 191, 201, 220, 229, 237, 248, 258};
inline constexpr uint16_t x_1_321[] = {0, 12, 22, 34, 44, 51, 62, 80, 102, 114, 123, 130, 138, 146, 156, 175, 183, 193, 214, 226, 237, 245};
inline constexpr uint16_t x_1_322[] = {0, 11, 22, 32, 53, 63, 68, 75, 86, 107, 117, 122, 127, 134, 145, 156, 166, 187, 198, 210, 218, 227};
inline constexpr uint16_t x_1_325[] = {0, 13, 26, 40, 49, 59, 70, 82, 104, 118, 132, 146};
inline constexpr uint16_t x_1_326[] = {0, 11, 23, 37, 50, 72, 85, 98, 112, 121, 131, 142, 154};
inline constexpr uint16_t x_1_327[] = {0, 13, 27, 41, 51, 61, 75, 97, 110, 122, 136, 150, 163, 177};
inline constexpr uint16_t x_1_328[] = {0, 12, 26, 48, 61, 72, 85, 97, 109};
inline constexpr uint16_t x_1_329[] = {0, 14, 25, 38, 51, 65, 78};
inline constexpr uint16_t x_1_330[] = {0, 10, 31, 43, 64, 78, 91};
inline constexpr uint16_t x_1_331[] = {0, 10, 31, 43, 63, 75};
inline constexpr uint16_t x_1_332[] = {0, 14, 27, 48, 60, 81, 95, 108};
inline constexpr uint16_t x_1_333[] = {0, 13, 26, 40, 54, 67, 89, 103, 116, 127, 140};
inline constexpr uint16_t x_1_334[] = {0, 10, 28, 40, 54, 76, 89, 101};
inline constexpr uint16_t x_1_335[] = {0, 10, 30, 42, 56, 78, 91, 103};
inline constexpr uint16_t x_1_336[] = {0, 12, 25, 38, 51, 72, 85, 97, 106, 111, 116};
inline constexpr uint16_t x_1_337[] = {0, 11, 23, 37, 50, 71, 83, 97, 119, 132, 143, 156, 168, 180};
inline constexpr uint16_t x_1_338[] = {0, 13, 26, 40, 62, 75, 86, 99, 111, 123};
inline constexpr uint16_t x_1_339[] = {0, 14, 25, 38, 51, 65, 78};
inline constexpr uint16_t x_1_340[] = {0, 10, 19, 31, 45, 58, 79, 91, 112, 126, 139};
inline constexpr uint16_t x_1_341[] = {0, 10, 31, 43, 63, 75, 94, 102, 114, 123, 131};
inline constexpr uint16_t x_1_342[] = {0, 14, 24, 35, 49, 68, 75, 85, 94, 103, 115, 123};
inline constexpr uint16_t x_1_343[] = {0, 14, 27, 48, 60, 81, 95, 108};
inline constexpr uint16_t x_1_344[] = {0, 12, 31, 38, 48, 57, 66, 78, 99, 111, 130, 142, 150};
inline constexpr uint16_t x_1_345[] = {0, 12, 31, 38, 48, 57, 66, 78, 99, 111, 130, 142, 151, 163, 175, 183};
inline constexpr uint16_t x_1_346[] = {0, 13, 26, 40, 54, 67, 89, 103, 116, 127, 140};
inline constexpr uint16_t x_1_347[] = {0, 13, 33, 45, 59, 72, 85, 99, 111, 124};
inline constexpr uint16_t x_1_348[] = {0, 13, 26, 40, 62, 76, 88, 100, 109, 119, 132, 145};
inline constexpr uint16_t x_1_349[] = {0, 14, 26, 39};
inline constexpr uint16_t x_1_350[] = {0, 11, 23, 37, 50, 71, 84, 97, 111, 133, 146, 157, 170, 182, 194};
inline constexpr uint16_t x_1_351[] = {0, 12, 25, 37, 48, 61};
inline constexpr uint16_t x_1_354[] = {0, 11, 24, 35, 48, 62, 84, 96, 107, 117, 130};
inline constexpr uint16_t x_1_355[] = {0, 12, 22, 31, 50, 58, 79, 91, 99, 106, 112, 119};
inline constexpr uint16_t x_1_356[] = {0, 9, 17, 28, 38, 57, 65, 86, 97, 106, 111, 118, 129, 139, 148, 155};
inline constexpr uint16_t x_1_357[] = {0, 12, 21, 28, 35, 55, 65, 76};
inline constexpr uint16_t x_1_358[] = {0, 12, 20, 31, 41, 50, 58};
inline constexpr uint16_t x_1_359[] = {0, 10, 17, 26};
inline constexpr uint16_t x_1_360[] = {0, 12, 22, 33, 45, 65, 77, 85, 93, 103};
inline constexpr uint16_t x_1_361[] = {0, 9, 16, 27, 35};
inline constexpr uint16_t x_1_362[] = {0, 12, 22, 32, 43, 54};
inline constexpr uint16_t x_1_363[] = {0, 12, 18, 27, 39, 61, 71, 79, 88, 99, 110};
inline constexpr uint16_t x_1_364[] = {0, 9, 18, 28};
inline constexpr uint16_t x_1_365[] = {0, 11, 23, 33, 40, 51, 61, 71, 92, 102, 112, 119, 130, 140, 148};
inline constexpr uint16_t x_1_366[] = {0, 13, 23, 33, 44, 52, 71, 84, 94, 105};
inline constexpr uint16_t x_1_367[] = {0, 11, 22, 34, 42, 51, 63, 71};
inline constexpr uint16_t x_1_368[] = {0, 13, 25, 38, 51, 73, 87, 101, 115, 128};
inline constexpr uint16_t x_1_369[] = {0, 14, 26, 37, 49, 62, 75};
inline constexpr uint16_t x_1_370[] = {0, 11, 21, 35, 48, 70, 81, 94, 106, 119, 133, 155, 165, 175};
inline constexpr uint16_t x_1_371[] = {0, 11, 23, 37, 50, 72, 85, 98, 110, 121, 133, 146, 160, 174};
inline constexpr uint16_t x_1_372[] = {0, 13, 27, 41, 51, 61, 75};
inline constexpr uint16_t x_1_373[] = {0, 11, 24, 38, 51, 73, 86, 99, 112, 125, 138};
inline constexpr uint16_t x_1_374[] = {0, 14, 36, 50, 62, 73, 85, 98, 111};
inline constexpr uint16_t x_1_375[] = {0, 14, 26, 39, 49, 59, 73, 95, 109, 123, 132, 141, 154};
inline constexpr uint16_t x_1_376[] = {0, 13, 26, 40, 53, 66, 78, 91, 104, 126, 140, 153};
inline constexpr uint16_t x_1_377[] = {0, 14, 27, 36, 46, 68, 79, 92, 103};
inline constexpr uint16_t x_1_378[] = {0, 10, 20, 42, 56, 70, 82, 95, 117, 128, 141, 152, 165, 178};
inline constexpr uint16_t x_1_379[] = {0, 14, 27, 38, 51, 65, 87, 101, 113, 122, 132, 145};
inline constexpr auto glyphRuns = [] {
    std::array<std::array<GlyphRun, count>, 7> runs{};
    runs[0][161] = {x_0_161, std::size(x_0_161)};
    runs[0][293] = {x_0_293, std::size(x_0_293)};
    runs[0][312] = {x_0_312, std::size(x_0_312)};
    runs[0][325] = {x_0_325, std::size(x_0_325)};
    runs[0][326] = {x_0_326, std::size(x_0_326)};
    runs[0][327] = {x_0_327, std::size(x_0_327)};
    runs[0][328] = {x_0_328, std::size(x_0_328)};
    runs[0][329] = {x_0_329, std::size(x_0_329)};
    runs[0][330] = {x_0_330, std::size(x_0_330)};
    runs[0][331] = {x_0_331, std::size(x_0_331)};
    runs[0][332] = {x_0_332, std::size(x_0_332)};
    runs[0][333] = {x_0_333, std::size(x_0_333)};
    runs[0][334] = {x_0_334, std::size(x_0_334)};
    runs[0][335] = {x_0_335, std::size(x_0_335)};
    runs[0][336] = {x_0_336, std::size(x_0_336)};
    runs[0][337] = {x_0_337, std::size(x_0_337)};
    runs[0][338] = {x_0_338, std::size(x_0_338)};
    runs[0][339] = {x_0_339, std::size(x_0_339)};
    runs[0][340] = {x_0_340, std::size(x_0_340)};
    runs[0][341] = {x_0_341, std::size(x_0_341)};
    runs[0][342] = {x_0_342, std::size(x_0_342)};
    runs[0][343] = {x_0_343, std::size(x_0_343)};
    runs[0][344] = {x_0_344, std::size(x_0_344)};
    runs[0][345] = {x_0_345, std::size(x_0_345)};
    runs[0][346] = {x_0_346, std::size(x_0_346)};
    runs[0][347] = {x_0_347, std::size(x_0_347)};
    runs[0][348] = {x_0_348, std::size(x_0_348)};
    runs[0][349] = {x_0_349, std::size(x_0_349)};
    runs[0][350] = {x_0_350, std::size(x_0_350)};
    runs[0][351] = {x_0_351, std::size(x_0_351)};
    runs[0][354] = {x_0_354, std::size(x_0_354)};
    runs[0][368] = {x_0_368, std::size(x_0_368)};
    runs[0][369] = {x_0_369, std::size(x_0_369)};
    runs[0][370] = {x_0_370, std::size(x_0_370)};
    runs[0][371] = {x_0_371, std::size(x_0_371)};
    runs[0][372] = {x_0_372, std::size(x_0_372)};
    runs[0][373] = {x_0_373, std::size(x_0_373)};
    runs[0][374] = {x_0_374, std::size(x_0_374)};
    runs[0][375] = {x_0_375, std::size(x_0_375)};
    runs[0][376] = {x_0_376, std::size(x_0_376)};
    runs[0][377] = {x_0_377, std::size(x_0_377)};
    runs[0][378] = {x_0_378, std::size(x_0_378)};
    runs[0][379] = {x_0_379, std::size(x_0_379)};
    runs[1][161] = {x_1_161, std::size(x_1_161)};
    runs[1][293] = {x_1_293, std::size(x_1_293)};
    runs[1][294] = {x_1_294, std::size(x_1_294)};
    runs[1][295] = {x_1_295, std::size(x_1_295)};
    runs[1][296] = {x_1_296, std::size(x_1_296)};
    runs[1][297] = {x_1_297, std::size(x_1_297)};
    runs[1][298] = {x_1_298, std::size(x_1_298)};
    runs[1][299] = {x_1_299, std::size(x_1_299)};
    runs[1][301] = {x_1_301, std::size(x_1_301)};
    runs[1][302] = {x_1_302, std::size(x_1_302)};
    runs[1][303] = {x_1_303, std::size(x_1_303)};
    runs[1][304] = {x_1_304, std::size(x_1_304)};
    runs[1][305] = {x_1_305, std::size(x_1_305)};
    runs[1][306] = {x_1_306, std::size(x_1_306)};
    runs[1][307] = {x_1_307, std::size(x_1_307)};
    runs[1][308] = {x_1_308, std::size(x_1_308)};
    runs[1][310] = {x_1_310, std::size(x_1_310)};
    runs[1][311] = {x_1_311, std::size(x_1_311)};
    runs[1][312] = {x_1_312, std::size(x_1_312)};
    runs[1][313] = {x_1_313, std::size(x_1_313)};
    runs[1][314] = {x_1_314, std::size(x_1_314)};
    runs[1][316] = {x_1_316, std::size(x_1_316)};
    runs[1][320] = {x_1_320, std::size(x_1_320)};
    runs[1][321] = {x_1_321, std::size(x_1_321)};
    runs[1][322] = {x_1_322, std::size(x_1_322)};
    runs[1][325] = {x_1_325, std::size(x_1_325)};
    runs[1][326] = {x_1_326, std::size(x_1_326)};
    runs[1][327] = {x_1_327, std::size(x_1_327)};
    runs[1][328] = {x_1_328, std::size(x_1_328)};
    runs[1][329] = {x_1_329, std::size(x_1_329)};
    runs[1][330] = {x_1_330, std::size(x_1_330)};
    runs[1][331] = {x_1_331, std::size(x_1_331)};
    runs[1][332] = {x_1_332, std::size(x_1_332)};
    runs[1][333] = {x_1_333, std::size(x_1_333)};
    runs[1][334] = {x_1_334, std::size(x_1_334)};
    runs[1][335] = {x_1_335, std::size(x_1_335)};
    runs[1][336] = {x_1_336, std::size(x_1_336)};
    runs[1][337] = {x_1_337, std::size(x_1_337)};
    runs[1][338] = {x_1_338, std::size(x_1_338)};
    runs[1][339] = {x_1_339, std::size(x_1_339)};
    runs[1][340] = {x_1_340, std::size(x_1_340)};
    runs[1][341] = {x_1_341, std::size(x_1_341)};
    runs[1][342] = {x_1_342, std::size(x_1_342)};
    runs[1][343] = {x_1_343, std::size(x_1_343)};
    runs[1][344] = {x_1_344, std::size(x_1_344)};
    runs[1][345] = {x_1_345, std::size(x_1_345)};
    runs[1][346] = {x_1_346, std::size(x_1_346)};
    runs[1][347] = {x_1_347, std::size(x_1_347)};
    runs[1][348] = {x_1_348, std::size(x_1_348)};
    runs[1][349] = {x_1_349, std::size(x_1_349)};
    runs[1][350] = {x_1_350, std::size(x_1_350)};
    runs[1][351] = {x_1_351, std::size(x_1_351)};
    runs[1][354] = {x_1_354, std::size(x_1_354)};
    runs[1][355] = {x_1_355, std::size(x_1_355)};
    runs[1][356] = {x_1_356, std::size(x_1_356)};
    runs[1][357] = {x_1_357, std::size(x_1_357)};
    runs[1][358] = {x_1_358, std::size(x_1_358)};
    runs[1][359] = {x_1_359, std::size(x_1_359)};
    runs[1][360] = {x_1_360, std::size(x_1_360)};
    runs[1][361] = {x_1_361, std::size(x_1_361)};
    runs[1][362] = {x_1_362, std::size(x_1_362)};
    runs[1][363] = {x_1_363, std::size(x_1_363)};
    runs[1][364] = {x_1_364, std::size(x_1_364)};
    runs[1][365] = {x_1_365, std::size(x_1_365)};
    runs[1][366] = {x_1_366, std::size(x_1_366)};
    runs[1][367] = {x_1_367, std::size(x_1_367)};
    runs[1][368] = {x_1_368, std::size(x_1_368)};
    runs[1][369] = {x_1_369, std::size(x_1_369)};
    runs[1][370] = {x_1_370, std::size(x_1_370)};
    runs[1][371] = {x_1_371, std::size(x_1_371)};
    runs[1][372] = {x_1_372, std::size(x_1_372)};
    runs[1][373] = {x_1_373, std::size(x_1_373)};
    runs[1][374] = {x_1_374, std::size(x_1_374)};
    runs[1][375] = {x_1_375, std::size(x_1_375)};
    runs[1][376] = {x_1_376, std::size(x_1_376)};
    runs[1][377] = {x_1_377, std::size(x_1_377)};
    runs[1][378] = {x_1_378, std::size(x_1_378)};
    runs[1][379] = {x_1_379, std::size(x_1_379)};
    return runs;
}();
inline void bind(MenuCatalog& catalog, AppLang lang, void* page) {
    auto& locale = catalog.languages[int(lang)];
    locale.pages.assign(1, page);
    const auto& entries = sprites[int(lang)];
    locale.sprites.assign(std::begin(entries), std::end(entries));
    locale.runs = glyphRuns[int(lang)].data();
}
// Pass custom page displays through this function when constructing/rebuilding each locale.
inline const char* display(AppLang, unsigned id) {
    if (id >= count) return nullptr;
    return menuTokens[id].data();
}
inline constexpr unsigned SIMPLIFIED_CHINESEId = 138;
inline constexpr unsigned BORDERLESSId = 161;
inline constexpr unsigned MENU_STORYId = 293;
inline constexpr unsigned STORY_MELTYId = 294;
inline constexpr unsigned STORY_REACTId = 295;
inline constexpr unsigned STORY_MBACId = 296;
inline constexpr unsigned ARCADE_BOSS_RUSHId = 297;
inline constexpr unsigned STORY_AACCId = 298;
inline constexpr unsigned STORY_DRAMAId = 299;
inline constexpr unsigned STORY_HEROINE12Id = 300;
inline constexpr unsigned DRAMA_PYRAMIDId = 301;
inline constexpr unsigned DRAMA_PYRAMID_01Id = 302;
inline constexpr unsigned DRAMA_PYRAMID_02Id = 303;
inline constexpr unsigned DRAMA_PYRAMID_03Id = 304;
inline constexpr unsigned DRAMA_PYRAMID_04Id = 305;
inline constexpr unsigned DRAMA_PYRAMID_05Id = 306;
inline constexpr unsigned DRAMA_PYRAMID_06Id = 307;
inline constexpr unsigned DRAMA_PYRAMID_07Id = 308;
inline constexpr unsigned DRAMA_PYRAMID_08Id = 309;
inline constexpr unsigned DRAMA_PYRAMID_09Id = 310;
inline constexpr unsigned DRAMA_PYRAMID_10Id = 311;
inline constexpr unsigned DRAMA_LADIESId = 312;
inline constexpr unsigned DRAMA_LADIES_01Id = 313;
inline constexpr unsigned DRAMA_LADIES_02Id = 314;
inline constexpr unsigned DRAMA_LADIES_03Id = 315;
inline constexpr unsigned DRAMA_LADIES_04Id = 316;
inline constexpr unsigned DRAMA_LADIES_05Id = 317;
inline constexpr unsigned DRAMA_LADIES_06Id = 318;
inline constexpr unsigned DRAMA_LADIES_07Id = 319;
inline constexpr unsigned DRAMA_LADIES_08Id = 320;
inline constexpr unsigned DRAMA_LADIES_09Id = 321;
inline constexpr unsigned DRAMA_RADIOId = 322;
inline constexpr unsigned DRAMA_RADIO_01Id = 323;
inline constexpr unsigned DRAMA_RADIO_02Id = 324;
inline constexpr unsigned MENU_SURVIVALId = 325;
inline constexpr unsigned SURVIVAL_STARTId = 326;
inline constexpr unsigned SURVIVAL_RANKINGId = 327;
inline constexpr unsigned MENU_TAGId = 328;
inline constexpr unsigned TAG_MATCHUPId = 329;
inline constexpr unsigned TAG_MATCHUP_CPUId = 330;
inline constexpr unsigned TAG_MATCHUP_2PId = 331;
inline constexpr unsigned TAG_MATCHUP_CVCId = 332;
inline constexpr unsigned TAG_SUDDEN_DEATHId = 333;
inline constexpr unsigned TAG_P1_KEYId = 334;
inline constexpr unsigned TAG_P2_KEYId = 335;
inline constexpr unsigned TAG_PRESS_KEYId = 336;
inline constexpr unsigned TAG_STARTId = 337;
inline constexpr unsigned MENU_TEAMId = 338;
inline constexpr unsigned TEAM_MATCHUPId = 339;
inline constexpr unsigned TEAM_MATCHUP_CPUId = 340;
inline constexpr unsigned TEAM_MATCHUP_2PId = 341;
inline constexpr unsigned TEAM_MATCHUP_COOPId = 342;
inline constexpr unsigned TEAM_MATCHUP_CVCId = 343;
inline constexpr unsigned TEAM_MATCHUP_3PId = 344;
inline constexpr unsigned TEAM_MATCHUP_4PId = 345;
inline constexpr unsigned TEAM_SUDDEN_DEATHId = 346;
inline constexpr unsigned TEAM_TAKEOVERId = 347;
inline constexpr unsigned TEAM_MARKERSId = 348;
inline constexpr unsigned TEAM_MARKERS_AUTOId = 349;
inline constexpr unsigned TEAM_STARTId = 350;
inline constexpr unsigned TEAM_MARKERS_ALWAYSId = 351;
inline constexpr unsigned KOREANId = 352;
inline constexpr unsigned RUSSIANId = 353;
inline constexpr unsigned SYSTEM_VOICEId = 354;
inline constexpr unsigned VOICE_DEFAULTId = 355;
inline constexpr unsigned VOICE_MB2002_WARAKIAId = 356;
inline constexpr unsigned VOICE_MBAC_WLENId = 357;
inline constexpr unsigned VOICE_MBAC_ARCId = 358;
inline constexpr unsigned VOICE_MBAC_CIELId = 359;
inline constexpr unsigned VOICE_MBAC_AKIHAId = 360;
inline constexpr unsigned VOICE_MBAC_HISUIId = 361;
inline constexpr unsigned VOICE_MBAC_KOHAKUId = 362;
inline constexpr unsigned VOICE_MBAC_MIYAKOId = 363;
inline constexpr unsigned VOICE_MBAC_SIONId = 364;
inline constexpr unsigned VOICE_MBAC_SATSUKIId = 365;
inline constexpr unsigned VOICE_MBAC_AOKOId = 366;
inline constexpr unsigned VOICE_MBAC_NECOId = 367;
inline constexpr unsigned MENU_EXTRAId = 368;
inline constexpr unsigned MENU_SPECIALId = 369;
inline constexpr unsigned MENU_GIANT_ATTACKId = 370;
inline constexpr unsigned GIANT_ATTACK_STARTId = 371;
inline constexpr unsigned GIANT_ATTACK_RANKINGId = 372;
inline constexpr unsigned SPECIAL_SCENARIOId = 373;
inline constexpr unsigned SPECIAL_CGId = 374;
inline constexpr unsigned SPECIAL_MOVIESId = 375;
inline constexpr unsigned SPECIAL_ARTId = 376;
inline constexpr unsigned SPECIAL_MUSICId = 377;
inline constexpr unsigned SPECIAL_WIN_QUOTESId = 378;
inline constexpr unsigned MENU_CUSTOM_ONLINEId = 379;
inline constexpr unsigned FRENCHId = 380;
inline constexpr unsigned SPANISHId = 381;
} // namespace i18n::base_ui
