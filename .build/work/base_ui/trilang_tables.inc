#pragma once
#include "i18n/menu.h"
#include "i18n/gametext.h"
#include "i18n/windows_text.h"
namespace i18n::base_ui {
static_assert(int(AppLang::Jpn)==0 && int(AppLang::Eng)==1 && int(AppLang::Zh)==2);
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
static_assert(gameText[0] == "\xC1\xAC\xBB\xF7\xCA\xFD"); // TRAINING_COMBO
static_assert(gameText[1] == "\xC9\xCB\xBA\xA6"); // TRAINING_DAMAGE
static_assert(gameText[2] == "\xB6\xD4\xD5\xBD\xC9\xCB\xBA\xA6"); // TRAINING_VS_DAMAGE
static_assert(gameText[3] == "\xC9\xCB\xBA\xA6\xD0\xDE\xD5\xFD"); // TRAINING_HOSEI
static_assert(gameText[4] == "\xC4\xE6\xC1\xAC\xB3\xCD\xB7\xA3"); // TRAINING_PENALTY
static_assert(gameText[5] == "\xB4\xF2\xBB\xF7\xCE\xDE\xB5\xD0\xC9\xFA\xD0\xA7"); // TRAINING_DAGEKI_MUTEKI
static_assert(gameText[6] == "\xCD\xB6\xBC\xBC\xCE\xDE\xB5\xD0\xC9\xFA\xD0\xA7"); // TRAINING_NAGE_MUTEKI
static_assert(gameText[7] == "\xCE\xDE\xCA\xDC\xBB\xF7\xC5\xD0\xB6\xA8"); // TRAINING_YARARE
static_assert(gameText[8] == "\xB0\xD4\xCC\xE5"); // TRAINING_ARMOR
static_assert(gameText[9] == "\xB0\xD4\xCC\xE5\xC9\xFA\xD0\xA7"); // TRAINING_ARMOR_ON
static_assert(gameText[10] == "\xBD\xAB\xC7\xE5\xB3\xFD\xB2\xDB\xCE\xBB\x20\x25\x64\x20\xD6\xD0\xB5\xC4\xBC\xD9\xC8\xCB\xBB\xD8\xB7\xC5\xCA\xFD\xBE\xDD\xA1\xA3\xC8\xB7\xB6\xA8\xC2\xF0\xA3\xBF"); // TRAINING_REPLAY_INIT
static_assert(gameText[11] == "\xB2\xDB\xCE\xBB\x20\x25\x64\x20\xD2\xD1\xD3\xD0\xBC\xD9\xC8\xCB\xBB\xD8\xB7\xC5\xCA\xFD\xBE\xDD\xA1\xA3\xD2\xAA\xB8\xB2\xB8\xC7\xC2\xF0\xA3\xBF"); // TRAINING_REPLAY_WRITE
static_assert(gameText[12] == "\xD2\xAA\xB7\xB5\xBB\xD8\xBD\xC7\xC9\xAB\xD1\xA1\xD4\xF1\xBB\xAD\xC3\xE6\xC2\xF0\xA3\xBF"); // TRAINING_RETURN_CHARA
static_assert(gameText[13] == "\xD2\xAA\xB7\xB5\xBB\xD8\xD6\xF7\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // TRAINING_RETURN_MAIN
static_assert(gameText[14] == "\xD2\xAA\xB7\xB5\xBB\xD8\xCD\xF8\xC2\xE7\xB6\xD4\xD5\xBD\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // BATTLE_RETURN_NET
static_assert(gameText[15] == "\xD2\xAA\xB7\xB5\xBB\xD8\xD6\xF7\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // BATTLE_RETURN_MAIN
static_assert(gameText[16] == "\xD2\xAA\xB7\xB5\xBB\xD8\xBD\xC7\xC9\xAB\xD1\xA1\xD4\xF1\xBB\xAD\xC3\xE6\xC2\xF0\xA3\xBF"); // BATTLE_RETURN_CHARA
static_assert(gameText[17] == "\xD2\xAA\xB7\xB5\xBB\xD8\xC2\xBC\xCF\xF1\xD1\xA1\xD4\xF1\xBB\xAD\xC3\xE6\xC2\xF0\xA3\xBF"); // BATTLE_RETURN_REPLAY
static_assert(gameText[18] == "\xD2\xAA\xB7\xB5\xBB\xD8\xCD\xF8\xC2\xE7\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // BATTLE_RETURN_RANK
static_assert(gameText[19] == "\xD2\xAA\xB7\xB5\xBB\xD8\xB7\xBF\xBC\xE4\xC2\xF0\xA3\xBF"); // BATTLE_RETURN_PLAYER
static_assert(gameText[20] == "\xCF\xB5\xCD\xB3\xB2\xBB\xD6\xA7\xB3\xD6\xB4\xCB\xB5\xD8\xD6\xB7\xD7\xE5\xA1\xA3"); // NETWORK_ERROR1
static_assert(gameText[21] == "\xD5\xD2\xB2\xBB\xB5\xBD\xD4\xB6\xB3\xCC\xD3\xA6\xD3\xC3\xB3\xCC\xD0\xF2\xA1\xA3"); // NETWORK_ERROR2
static_assert(gameText[22] == "\xCE\xDE\xB7\xA8\xCF\xF2\xB7\xFE\xCE\xF1\xC6\xF7\xB7\xA2\xCB\xCD\xCA\xFD\xBE\xDD\xA1\xA3"); // NETWORK_ERROR3
static_assert(gameText[23] == "\xB4\xAB\xC8\xEB\xC1\xCB\xCE\xDE\xD0\xA7\xB5\xC4\xBB\xBA\xB3\xE5\xC7\xF8\xA1\xA3"); // NETWORK_ERROR4
static_assert(gameText[24] == "\xCE\xDE\xB7\xA8\xCA\xB6\xB1\xF0\xB2\xCE\xCA\xFD\xA1\xA3"); // NETWORK_ERROR5
static_assert(gameText[25] == "\xB4\xCB\xCC\xD7\xBD\xD3\xD7\xD6\xD2\xD1\xB1\xBB\xD5\xBC\xD3\xC3\xA1\xA3"); // NETWORK_ERROR6
static_assert(gameText[26] == "\xCC\xD7\xBD\xD3\xD7\xD6\xCA\xFD\xC1\xBF\xD2\xD1\xB4\xEF\xC9\xCF\xCF\xDE\xA1\xA3"); // NETWORK_ERROR7
static_assert(gameText[27] == "\xC4\xDA\xB4\xE6\xB2\xBB\xD7\xE3\xA1\xA3"); // NETWORK_ERROR8
static_assert(gameText[28] == "\xCA\xB9\xD3\xC3\xC1\xCB\xC9\xD0\xCE\xB4\xC1\xAC\xBD\xD3\xB5\xC4\xCC\xD7\xBD\xD3\xD7\xD6\xA1\xA3"); // NETWORK_ERROR9
static_assert(gameText[29] == "\xC1\xAC\xBD\xD3\xB3\xAC\xCA\xB1\xA1\xA3"); // NETWORK_ERROR10
static_assert(gameText[30] == "\xB5\xD8\xD6\xB7\xD6\xD0\xBA\xAC\xD3\xD0\xCE\xDE\xD0\xA7\xD7\xD6\xB6\xCE\xA1\xA3"); // NETWORK_ERROR11
static_assert(gameText[31] == "\xC1\xAC\xBD\xD3\xD6\xD0\xB6\xCF\xA1\xA3"); // NETWORK_ERROR12
static_assert(gameText[32] == "\xCE\xB4\xD6\xAA\xB4\xED\xCE\xF3\xA1\xA3"); // NETWORK_ERROR13
static_assert(gameText[33] == "\xC9\xD0\xCE\xB4\xD4\xD8\xC8\xEB\xCE\xC4\xB1\xBE\xCE\xC4\xBC\xFE\xA1\xA3"); // SCRIPT_ERROR
static_assert(gameText[34] == "\xB4\xB4\xBD\xA8\xCF\xDF\xB3\xCC\xCA\xA7\xB0\xDC\xA1\xA3"); // CHARADATA_ERROR
static_assert(gameText[35] == "\xC9\xE8\xB6\xA8\xCF\xF2\xC9\xCF\xB5\xC4\xB7\xBD\xCF\xF2\xBC\xFC\xA1\xA3"); // KEYCONFIG_UP
static_assert(gameText[36] == "\xC9\xE8\xB6\xA8\xCF\xF2\xCF\xC2\xB5\xC4\xB7\xBD\xCF\xF2\xBC\xFC\xA1\xA3"); // KEYCONFIG_DOWN
static_assert(gameText[37] == "\xC9\xE8\xB6\xA8\xCF\xF2\xD7\xF3\xB5\xC4\xB7\xBD\xCF\xF2\xBC\xFC\xA1\xA3"); // KEYCONFIG_LEFT
static_assert(gameText[38] == "\xC9\xE8\xB6\xA8\xCF\xF2\xD3\xD2\xB5\xC4\xB7\xBD\xCF\xF2\xBC\xFC\xA1\xA3"); // KEYCONFIG_RIGHT
static_assert(gameText[39] == "\xD3\xC3\xD3\xDA\xB4\xF2\xBF\xAA\xB2\xCB\xB5\xA5\xBB\xF2\xD4\xDD\xCD\xA3\xD3\xCE\xCF\xB7\xA1\xA3"); // KEYCONFIG_PAUSE
static_assert(gameText[40] == "\xD3\xC3\xD3\xDA\xD4\xDA\xB2\xCB\xB5\xA5\xD6\xD0\xC8\xB7\xC8\xCF\xA1\xA3\x5C\x6E\xA1\xF9\xBD\xA8\xD2\xE9\xD3\xEB\x20\x41\x20\xBC\xFC\xC9\xE8\xCE\xAA\xCD\xAC\xD2\xBB\xB0\xB4\xBC\xFC\xA1\xA3"); // KEYCONFIG_ENTER
static_assert(gameText[41] == "\xD3\xC3\xD3\xDA\xD4\xDA\xB2\xCB\xB5\xA5\xD6\xD0\xC8\xA1\xCF\xFB\xA1\xA3\x5C\x6E\xA1\xF9\xBD\xA8\xD2\xE9\xD3\xEB\x20\x42\x20\xBC\xFC\xC9\xE8\xCE\xAA\xCD\xAC\xD2\xBB\xB0\xB4\xBC\xFC\xA1\xA3"); // KEYCONFIG_CANCEL
static_assert(gameText[42] == "\xD3\xC3\xD3\xDA\xC7\xE1\xB9\xA5\xBB\xF7\xA1\xA3"); // KEYCONFIG_A
static_assert(gameText[43] == "\xD3\xC3\xD3\xDA\xD6\xD0\xB9\xA5\xBB\xF7\xA1\xA3"); // KEYCONFIG_B
static_assert(gameText[44] == "\xD3\xC3\xD3\xDA\xD6\xD8\xB9\xA5\xBB\xF7\xA1\xA3"); // KEYCONFIG_C
static_assert(gameText[45] == "\xD3\xC3\xD3\xDA\xB6\xDC\xB7\xC0\xA1\xA3"); // KEYCONFIG_D
static_assert(gameText[46] == "\xD3\xC3\xD3\xDA\xBF\xEC\xCB\xD9\xB6\xAF\xD7\xF7\xA1\xA3"); // KEYCONFIG_QA
static_assert(gameText[47] == "\xB9\xA6\xC4\xDC\xBC\xFC\x20\x31\xA1\xA3\x5C\x6E\xA1\xF9\xB4\xCB\xCF\xEE\xBF\xC9\xC1\xF4\xBF\xD5\xA1\xA3\x5C\x6E\xA1\xF9\xC7\xEB\xB1\xDC\xC3\xE2\xD3\xEB\xC6\xE4\xCB\xFB\xB0\xB4\xBC\xFC\xD6\xD8\xB8\xB4\xA1\xA3"); // KEYCONFIG_FC1
static_assert(gameText[48] == "\xB9\xA6\xC4\xDC\xBC\xFC\x20\x32\xA1\xA3\x5C\x6E\xA1\xF9\xB4\xCB\xCF\xEE\xBF\xC9\xC1\xF4\xBF\xD5\xA1\xA3\x5C\x6E\xA1\xF9\xC7\xEB\xB1\xDC\xC3\xE2\xD3\xEB\xC6\xE4\xCB\xFB\xB0\xB4\xBC\xFC\xD6\xD8\xB8\xB4\xA1\xA3"); // KEYCONFIG_FC2
static_assert(gameText[49] == "\xD3\xC3\xD3\xDA\xCD\xAC\xCA\xB1\xB0\xB4\xCF\xC2\x20\x41\x20\xBC\xFC\xD3\xEB\x20\x42\x20\xBC\xFC\xA1\xA3\x5C\x6E\xA1\xF9\xB4\xCB\xCF\xEE\xBF\xC9\xC1\xF4\xBF\xD5\xA1\xA3\x5C\x6E\xA1\xF9\xC7\xEB\xB1\xDC\xC3\xE2\xD3\xEB\xC6\xE4\xCB\xFB\xB0\xB4\xBC\xFC\xD6\xD8\xB8\xB4\xA1\xA3"); // KEYCONFIG_EX
static_assert(gameText[50] == "\xD0\xED\xBF\xC9\xD6\xA4\x20\x49\x44\x20\xB4\xED\xCE\xF3"); // LICENSE_ERROR
static_assert(gameText[51] == "\xCE\xDE\xB7\xA8\xB6\xC1\xC8\xA1\xD0\xED\xBF\xC9\xD6\xA4\x20\x49\x44\xA1\xA3\xD3\xCE\xCF\xB7\xBC\xB4\xBD\xAB\xCD\xCB\xB3\xF6\xA1\xA3"); // LICENSE_ERROR_FINISH
static_assert(gameText[52] == "\x44\x69\x72\x65\x63\x74\x33\x44\x20\xB3\xF5\xCA\xBC\xBB\xAF\xCA\xA7\xB0\xDC\xA1\xA3"); // STARTUP_ERROR1
static_assert(gameText[53] == "\xCE\xDE\xB7\xA8\xD4\xD8\xC8\xEB\xD3\xCE\xCF\xB7\xCA\xFD\xBE\xDD\xA1\xA3\x5C\x6E\xC7\xEB\xD6\xD8\xD0\xC2\xB0\xB2\xD7\xB0\xD3\xCE\xCF\xB7\xA1\xA3"); // STARTUP_ERROR2
static_assert(gameText[54] == "\xCE\xDE\xB7\xA8\xB4\xB4\xBD\xA8\x20\x44\x69\x72\x65\x63\x74\x33\x44\x20\xC9\xE8\xB1\xB8\xA1\xA3"); // STARTUP_ERROR3
static_assert(gameText[55] == "\xB1\xBE\xD7\xF7\xD2\xAA\xC7\xF3\xCF\xD4\xBF\xA8\xD6\xA7\xB3\xD6\x20\x53\x68\x61\x64\x65\x72\x20\x4D\x6F\x64\x65\x6C\x20\x33\x2E\x30\x20\xBB\xF2\xB8\xFC\xB8\xDF\xB0\xE6\xB1\xBE\xA1\xA3\x5C\x6E\xB5\xB1\xC7\xB0\xB5\xE7\xC4\xD4\xCE\xB4\xB4\xEF\xB5\xBD\xB4\xCB\xD2\xAA\xC7\xF3\xA1\xA3\x5C\x6E\xBC\xCC\xD0\xF8\xD4\xCB\xD0\xD0\xBF\xC9\xC4\xDC\xB3\xF6\xCF\xD6\xBA\xDA\xC6\xC1\xA1\xA2\xCD\xB8\xC3\xF7\xD0\xA7\xB9\xFB\xD2\xEC\xB3\xA3\xBB\xF2\xBF\xA8\xCB\xC0\xA1\xA3\x5C\x6E\xA3\xA8\xB5\xB1\xC7\xB0\xCF\xD4\xBF\xA8\xA3\xBA\x25\x73\xA3\xA9\x5C\x6E\x5C\x6E\xD2\xAA\xBC\xCC\xD0\xF8\xC2\xF0\xA3\xBF"); // STARTUP_ERROR4
static_assert(gameText[56] == "\xCF\xD4\xBF\xA8\xBC\xE6\xC8\xDD\xD0\xD4\xBC\xEC\xB2\xE9"); // STARTUP_ERROR5
static_assert(gameText[57] == "\xB6\xD4\xD5\xBD\xCA\xB1\xBC\xE4\xB9\xFD\xB3\xA4\xA3\xAC\xCE\xDE\xB7\xA8\xB1\xA3\xB4\xE6\xB1\xBE\xB3\xA1\xC2\xBC\xCF\xF1\xA1\xA3"); // WINNERDEMO_MENU1
static_assert(gameText[58] == "\xD2\xD1\xB1\xA3\xB4\xE6\xC2\xBC\xCF\xF1\xA1\xB8\x25\x73\xA1\xB9\xA1\xA3"); // WINNERDEMO_MENU2
static_assert(gameText[59] == "\xCE\xDE\xB7\xA8\xB1\xA3\xB4\xE6\xC2\xBC\xCF\xF1\xA1\xA3"); // WINNERDEMO_MENU3
static_assert(gameText[60] == "\xC2\xBC\xCF\xF1\xD2\xD1\xB1\xA3\xB4\xE6\xD4\xDA\xA1\xB8\x25\x73\xA1\xB9\xA1\xA3"); // WINNERDEMO_MENU4
static_assert(gameText[61] == "\xD2\xAA\xBD\xE1\xCA\xF8\xB6\xD4\xD5\xBD\xB2\xA2\xB7\xB5\xBB\xD8\xCD\xF8\xC2\xE7\xB6\xD4\xD5\xBD\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // WINNERDEMO_MENU5
static_assert(gameText[62] == "\xD2\xAA\xB7\xB5\xBB\xD8\xCD\xF8\xC2\xE7\xB6\xD4\xD5\xBD\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // WINNERDEMO_MENU6
static_assert(gameText[63] == "\xD2\xAA\xB7\xB5\xBB\xD8\xD6\xF7\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // CHARASELECT_RETURN_MAIN
static_assert(gameText[64] == "\xD2\xAA\xB7\xB5\xBB\xD8\xB1\xEA\xCC\xE2\xBB\xAD\xC3\xE6\xC2\xF0\xA3\xBF"); // GAMEMENU_RETURN_TITLE
static_assert(gameText[65] == "\xD2\xAA\xCD\xCB\xB3\xF6\xD3\xCE\xCF\xB7\xC2\xF0\xA3\xBF"); // GAMEMENU_RETURN_END
static_assert(gameText[66] == "\xC7\xEB\xB0\xB4\xCF\xC2\xD2\xAA\xB7\xD6\xC5\xE4\xB5\xC4\xB0\xB4\xBC\xFC\xA1\xA3"); // KEYSETTING_PRESS_KEY
static_assert(gameText[67] == "\x5C\x40\x43\x4F\x4C\x4F\x52\x40\x3C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x2C\x30\x3E\xA1\xA1\xA1\xA1\x5C\x40\x43\x4F\x4C\x4F\x52\x40\x3C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x2C\x32\x35\x35\x3E\xC7\xEB\xB0\xB4\xCF\xC2\xD2\xAA\xB7\xD6\xC5\xE4\xB5\xC4\xB0\xB4\xBC\xFC\xA1\xA3\x5C\x6E\xB0\xB4\x20\x42\x41\x43\x4B\x20\xBC\xFC\xC7\xE5\xB3\xFD\xB0\xF3\xB6\xA8\xA1\xA3"); // KEYSETTING_PRESS_BUTTON
static_assert(gameText[68] == "\xD2\xAA\xC9\xBE\xB3\xFD\xD5\xE2\xB7\xDD\xC2\xBC\xCF\xF1\xC2\xF0\xA3\xBF"); // REPLAYLIST_DELETE
static_assert(gameText[69] == "\xC8\xB7\xC8\xCF\xA3\xBA\xB2\xA5\xB7\xC5\xA1\xA1\xC8\xA1\xCF\xFB\xA3\xBA\xB7\xB5\xBB\xD8\xA1\xA1\x53\x54\x41\x52\x54\xA3\xBA\xC9\xBE\xB3\xFD"); // REPLAYLIST_GUIDE
static_assert(gameText[70] == "\xD5\xFD\xD4\xDA\xB3\xF5\xCA\xBC\xBB\xAF"); // NET_MESSAGE_INIT
static_assert(gameText[71] == "\xD5\xFD\xD4\xDA\xCF\xC2\xD4\xD8"); // NET_MESSAGE_INITDOWNLOAD
static_assert(gameText[72] == "\xD5\xFD\xD4\xDA\xC9\xCF\xB4\xAB"); // NET_MESSAGE_INITUPLOAD
static_assert(gameText[73] == "\xD5\xFD\xD4\xDA\xCB\xD1\xCB\xF7"); // NET_MESSAGE_SEARCH
static_assert(gameText[74] == "\xD5\xFD\xD4\xDA\xB2\xE2\xC1\xBF\xCD\xF8\xC2\xE7\xD1\xD3\xB3\xD9"); // NET_MESSAGE_RTTCHECKING
static_assert(gameText[75] == "\xD5\xFD\xD4\xDA\xC1\xAC\xBD\xD3"); // NET_MESSAGE_CONNECT
static_assert(gameText[76] == "\xD5\xFD\xD4\xDA\xB4\xB4\xBD\xA8\xB7\xBF\xBC\xE4"); // NET_MESSAGE_CREATE
static_assert(gameText[77] == "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4"); // NET_MESSAGE_MATCHING
static_assert(gameText[78] == "\xD5\xFD\xD4\xDA\xC8\xA1\xCF\xFB"); // NET_MESSAGE_CANCEL
static_assert(gameText[79] == "\xD5\xFD\xD4\xDA\xCD\xAC\xB2\xBD"); // NET_MESSAGE_SYNC
static_assert(gameText[80] == "\xD5\xFD\xD4\xDA\xCD\xA8\xD0\xC5"); // NET_MESSAGE_SERVERCONNECT
static_assert(gameText[81] == "\xD5\xFD\xD4\xDA\xC9\xCF\xB4\xAB\xC2\xBC\xCF\xF1"); // NET_MESSAGE_REPLAYUPLOADING
static_assert(gameText[82] == "\xD5\xFD\xD4\xDA\xCF\xC2\xD4\xD8\xC2\xBC\xCF\xF1"); // NET_MESSAGE_REPLAYDOWNLOADING
static_assert(gameText[83] == "\xD2\xD1\xD5\xD2\xB5\xBD\xB6\xD4\xCA\xD6\xA1\xA3"); // NET_MESSAGE_MATCHING_SUCCESS
static_assert(gameText[84] == "\xCD\xF8\xC2\xE7\xB3\xF5\xCA\xBC\xBB\xAF\xCA\xA7\xB0\xDC\xA1\xA3"); // NET_MESSAGE_ERROR_INIT
static_assert(gameText[85] == "\xD3\xEB\x20\x53\x74\x65\x61\x6D\x20\xB7\xFE\xCE\xF1\xC6\xF7\xB5\xC4\xC1\xAC\xBD\xD3\xD6\xD0\xB6\xCF\xA1\xA3\x5C\x6E\xBC\xB4\xBD\xAB\xB7\xB5\xBB\xD8\xD6\xF7\xB2\xCB\xB5\xA5\xA1\xA3"); // NET_MESSAGE_ERROR_DISCONNECT
static_assert(gameText[86] == "\xC4\xE3\xB5\xC4\xD5\xCB\xBB\xA7\xD2\xD1\xC6\xF4\xD3\xC3\xBC\xD2\xB3\xA4\xBF\xD8\xD6\xC6\xA1\xA3\x5C\x6E\xCE\xDE\xB7\xA8\xCA\xB9\xD3\xC3\xD4\xDA\xCF\xDF\xB7\xFE\xCE\xF1\xA1\xA3"); // NET_MESSAGE_ERROR_RATING_AGE
static_assert(gameText[87] == "\xB4\xB4\xBD\xA8\xB7\xBF\xBC\xE4\xCA\xB1\xB7\xA2\xC9\xFA\xB4\xED\xCE\xF3\xA1\xA3"); // NET_MESSAGE_ERROR_CREATE
static_assert(gameText[88] == "\xB7\xBF\xBC\xE4\xC3\xFB\xB3\xC6\xCE\xDE\xD0\xA7\xA1\xA3"); // NET_MESSAGE_ERROR_SESSIONNAME
static_assert(gameText[89] == "\xC6\xA5\xC5\xE4\xCA\xA7\xB0\xDC\xA1\xA3"); // NET_MESSAGE_ERROR_MATCHING
static_assert(gameText[90] == "\xCB\xD1\xCB\xF7\xB7\xBF\xBC\xE4\xCA\xB1\xB7\xA2\xC9\xFA\xB4\xED\xCE\xF3\xA1\xA3"); // NET_MESSAGE_ERROR_SEARCH
static_assert(gameText[91] == "\xCA\xDC\xCD\xA8\xD0\xC5\xCB\xD9\xB6\xC8\xCF\xDE\xD6\xC6\xA3\xAC\xCE\xDE\xB7\xA8\xBC\xD3\xC8\xEB\xB7\xBF\xBC\xE4\xA1\xA3"); // NET_MESSAGE_ERROR_RTTFILTER
static_assert(gameText[92] == "\xCE\xDE\xB7\xA8\xC1\xAC\xBD\xD3\xB7\xBF\xBC\xE4\xA1\xA3"); // NET_MESSAGE_ERROR_CONNECT
static_assert(gameText[93] == "\xB7\xBF\xBC\xE4\xD2\xD1\xC2\xFA\xA1\xA3"); // NET_MESSAGE_ERROR_OVER
static_assert(gameText[94] == "\xD3\xCE\xCF\xB7\xB0\xE6\xB1\xBE\xB2\xBB\xD2\xBB\xD6\xC2\xA3\xAC\xC1\xAC\xBD\xD3\xCA\xA7\xB0\xDC\xA1\xA3"); // NET_MESSAGE_ERROR_VERSION
static_assert(gameText[95] == "\xB0\xE6\xB1\xBE\xB2\xBB\xD2\xBB\xD6\xC2\xA3\xAC\xCE\xDE\xB7\xA8\xB2\xA5\xB7\xC5\xD5\xE2\xB7\xDD\xC2\xBC\xCF\xF1\xA1\xA3"); // NET_MESSAGE_ERROR_REPLAYVERSION
static_assert(gameText[96] == "\xC1\xAC\xBD\xD3\xD6\xD0\xB6\xCF\xA3\xAC\xBB\xF2\xB6\xD4\xCA\xD6\xC3\xBB\xD3\xD0\xCF\xEC\xD3\xA6\xA1\xA3"); // NET_MESSAGE_ERROR_RANKMATCH_LOSTBATTELER
static_assert(gameText[97] == "\xD3\xEB\xB6\xD4\xD5\xBD\xCD\xE6\xBC\xD2\xB5\xC4\xC1\xAC\xBD\xD3\xD6\xD0\xB6\xCF\xA1\xA3"); // NET_MESSAGE_ERROR_RANKMATCH_LEAVEBATTELER
static_assert(gameText[98] == "\xC1\xAC\xBD\xD3\xD6\xD0\xB6\xCF\xA3\xAC\xBB\xF2\xB7\xBF\xD6\xF7\xC3\xBB\xD3\xD0\xCF\xEC\xD3\xA6\xA1\xA3"); // NET_MESSAGE_ERROR_PLAYERMATCH_HOSTLOST
static_assert(gameText[99] == "\xC4\xE3\xD2\xD1\xB1\xBB\xB7\xBF\xD6\xF7\xD2\xC6\xB3\xF6\xB7\xBF\xBC\xE4\xA1\xA3"); // NET_MESSAGE_ERROR_PLAYERMATCH_KICKED
static_assert(gameText[100] == "\xB7\xBF\xBC\xE4\xD2\xD1\xBD\xE2\xC9\xA2\xA1\xA3"); // NET_MESSAGE_ERROR_PLAYERMATCH_BREAKUP
static_assert(gameText[101] == "\xD3\xEB\xB6\xD4\xD5\xBD\xCD\xE6\xBC\xD2\xB5\xC4\xC1\xAC\xBD\xD3\xD6\xD0\xB6\xCF\xA1\xA3"); // NET_MESSAGE_ERROR_PLAYERMATCH_LEAVEBATTELER
static_assert(gameText[102] == "\xCD\xF8\xC2\xE7\xD1\xD3\xB3\xD9\xB5\xBC\xD6\xC2\xD3\xEB\xD6\xF7\xBB\xFA\xB6\xCF\xBF\xAA\xC1\xAC\xBD\xD3\xA1\xA3\x5C\x6E\xB9\xDB\xD5\xBD\xBD\xE1\xCA\xF8\xA3\xAC\xBC\xB4\xBD\xAB\xB7\xB5\xBB\xD8\xCD\xF8\xC2\xE7\xB2\xCB\xB5\xA5\xA1\xA3"); // NET_MESSAGE_ERROR_PLAYERMATCH_SPECTATE_OVER
static_assert(gameText[103] == "\xCD\xE6\xBC\xD2\xB5\xC4\xB5\xC7\xC2\xBC\xD7\xB4\xCC\xAC\xD2\xD1\xB1\xE4\xB8\xFC\xA1\xA3\x5C\x6E\xBC\xB4\xBD\xAB\xB7\xB5\xBB\xD8\xB1\xEA\xCC\xE2\xBB\xAD\xC3\xE6\xA1\xA3"); // NET_MESSAGE_ERROR_SIGNCHANGE
static_assert(gameText[104] == "\xCE\xDE\xB7\xA8\xBB\xF1\xC8\xA1\xC5\xC5\xD0\xD0\xB0\xF1\xA1\xA3"); // NET_MESSAGE_ERROR_WEEKRANK
static_assert(gameText[105] == "\xD4\xC6\xB9\xA6\xC4\xDC\xC9\xD0\xCE\xB4\xC6\xF4\xD3\xC3\xA1\xA3"); // NET_MESSAGE_CLOUD_ERROR_00
static_assert(gameText[106] == "\xB8\xC3\xCD\xE6\xBC\xD2\xCE\xB4\xC6\xF4\xD3\xC3\xD4\xC6\xB9\xA6\xC4\xDC\xA1\xA3"); // NET_MESSAGE_CLOUD_ERROR_01
static_assert(gameText[107] == "\xC8\xE7\xB9\xFB\xB8\xFC\xB8\xC4\xC1\xCB\xD4\xC6\xB9\xA6\xC4\xDC\xC9\xE8\xD6\xC3\xA3\xAC\x5C\x6E\xC7\xEB\xCD\xCB\xB3\xF6\xB2\xA2\xD6\xD8\xD0\xC2\xBD\xF8\xC8\xEB\xCD\xF8\xC2\xE7\xC4\xA3\xCA\xBD\xA1\xA3"); // NET_MESSAGE_CLOUD
static_assert(gameText[108] == "\xC7\xEB\xD4\xDA\xC9\xE8\xD6\xC3\xD6\xD0\xC6\xF4\xD3\xC3\x20\x53\x74\x65\x61\x6D\x20\xD4\xC6\xA1\xA3"); // NET_MESSAGE_RANK_CLOUD
static_assert(gameText[109] == "\xBD\xA8\xD2\xE9\xD4\xDA\xC9\xE8\xD6\xC3\xD6\xD0\xC6\xF4\xD3\xC3\x20\x53\x74\x65\x61\x6D\x20\xD4\xC6\xA1\xA3"); // NET_MESSAGE_PLAYER_CLOUD
static_assert(gameText[110] == "\x53\x74\x65\x61\x6D\x20\xD4\xC6\xCE\xB4\xC6\xF4\xD3\xC3\xA3\xAC\xD5\xBD\xBC\xA8\xCE\xB4\xC4\xDC\xB8\xFC\xD0\xC2\xA1\xA3"); // NET_MESSAGE_RESULT_CLOUD
static_assert(gameText[111] == "\xD5\xD2\xB2\xBB\xB5\xBD\xCD\xE6\xBC\xD2\xD7\xCA\xC1\xCF\xA1\xA3\xD2\xAA\xB4\xB4\xBD\xA8\xD0\xC2\xD7\xCA\xC1\xCF\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_INFO_CREATE
static_assert(gameText[112] == "\xCE\xDE\xB7\xA8\xBB\xF1\xC8\xA1\xCD\xE6\xBC\xD2\xD7\xCA\xC1\xCF\xA1\xA3\xD2\xAA\xD6\xD8\xCA\xD4\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_INFO_RETRY
static_assert(gameText[113] == "\xB4\xB4\xBD\xA8\xD0\xC2\xD7\xCA\xC1\xCF\xBB\xE1\xD6\xD8\xD6\xC3\xCD\xE6\xBC\xD2\xD7\xCA\xC1\xCF\xA1\xA3\xC8\xB7\xB6\xA8\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_INFO_RECREATE
static_assert(gameText[114] == "\xB7\xFE\xCE\xF1\xC6\xF7\xD6\xD0\xD3\xD0\xC4\xE3\xB5\xC4\xCD\xE6\xBC\xD2\xD7\xCA\xC1\xCF\xA1\xA3\xD2\xAA\xBB\xD6\xB8\xB4\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_INFO_RESTORE
static_assert(gameText[115] == "\xD2\xAA\xB7\xB5\xBB\xD8\xD6\xF7\xB2\xCB\xB5\xA5\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_INFO_RETURN
static_assert(gameText[116] == "\xD2\xAA\xB1\xA3\xB4\xE6\xB1\xBE\xB3\xA1\xC2\xBC\xCF\xF1\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_REPLAYSAVE
static_assert(gameText[117] == "\xD2\xAA\xCF\xC2\xD4\xD8\xB8\xC3\xCD\xE6\xBC\xD2\xB5\xC4\xC2\xBC\xCF\xF1\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_REPLAYDOWNLOAD
static_assert(gameText[118] == "\xD2\xAA\xC0\xEB\xBF\xAA\xB7\xBF\xBC\xE4\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_OUTROOM
static_assert(gameText[119] == "\xD2\xAA\xBD\xE2\xC9\xA2\xB7\xBF\xBC\xE4\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_OUTROOMFORHOST
static_assert(gameText[120] == "\xD2\xAA\xBD\xAB\xD5\xE2\xCE\xBB\xB3\xC9\xD4\xB1\xD2\xC6\xB3\xF6\xB7\xBF\xBC\xE4\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_KICK
static_assert(gameText[121] == "\xD2\xAA\xBF\xAA\xCA\xBC\xD4\xDA\xD1\xB5\xC1\xB7\xD6\xD0\xB5\xC8\xB4\xFD\xB6\xD4\xD5\xBD\xC2\xF0\xA3\xBF"); // NET_MESSAGE_ASK_TRAININGWAIT
static_assert(gameText[122] == "\xD3\xD0\xCD\xE6\xBC\xD2\xBC\xD3\xC8\xEB\xA3\xAC\xC7\xEB\xB7\xB5\xBB\xD8\xB7\xBF\xBC\xE4\xA1\xA3"); // NET_MESSAGE_PLAYERCOMING
static_assert(gameText[123] == "\xC3\xBB\xD3\xD0\xD5\xD2\xB5\xBD\xB7\xBF\xBC\xE4\xA1\xA3"); // NET_MESSAGE_ROOMZERO
static_assert(gameText[124] == "\xBD\xAB\xD6\xD0\xB6\xCF\xB5\xB1\xC7\xB0\xD3\xCE\xCF\xB7\xA3\xAC\xC7\xB0\xCD\xF9\xCA\xDC\xD1\xFB\xB7\xBF\xBC\xE4\xA1\xA3\x5C\x6E\xB5\xB1\xC7\xB0\xBD\xF8\xB6\xC8\xB2\xBB\xBB\xE1\xB1\xA3\xB4\xE6\xA1\xA3"); // NET_MESSAGE_INVITE
static_assert(gameText[125] == "\xD5\xFD\xD4\xDA\xB4\xA6\xC0\xED\xC6\xE4\xCB\xFB\xB2\xD9\xD7\xF7\xA3\xAC\xD4\xDD\xCA\xB1\xCE\xDE\xB7\xA8\xBD\xD3\xCA\xDC\xD1\xFB\xC7\xEB\xA1\xA3"); // NET_MESSAGE_INVITE_ERROR
static_assert(gameText[126] == "\xD2\xD1\xBC\xD3\xC8\xEB\xD2\xBB\xB8\xF6\xB7\xBF\xBC\xE4\xA3\xAC\xD4\xDD\xCA\xB1\xCE\xDE\xB7\xA8\xBD\xD3\xCA\xDC\xD1\xFB\xC7\xEB\xA1\xA3"); // NET_MESSAGE_INVITE_SESSIONDOING
static_assert(gameText[127] == "\xCE\xDE\xB7\xA8\xB8\xFC\xD0\xC2\xCD\xE6\xBC\xD2\xD7\xCA\xC1\xCF\xA1\xA3"); // NET_MESSAGE_ERROR_INFOUPDATE
static_assert(gameText[128] == "\xD2\xAA\xD6\xD8\xCA\xD4\xC2\xF0\xA3\xBF"); // NET_MESSAGE_SCOREUP_ASK_RETRY
static_assert(gameText[129] == "\xD2\xAA\xC9\xCF\xB4\xAB\xCB\xF9\xB5\xC3\xB7\xD6\xCA\xFD\xC2\xF0\xA3\xBF\x5C\x6E\xA3\xA8\xBD\xF6\xCB\xA2\xD0\xC2\xB8\xF6\xC8\xCB\xD7\xEE\xB8\xDF\xB7\xD6\xCA\xB1\xA3\xAC\xB3\xC9\xBC\xA8\xB2\xC5\xBB\xE1\xC2\xBC\xC8\xEB\xB7\xFE\xCE\xF1\xC6\xF7\xC5\xC5\xD0\xD0\xB0\xF1\xA1\xA3\xA3\xA9"); // NET_MESSAGE_SCOREUP_UPLOAD
static_assert(gameText[130] == "\xD5\xFD\xD4\xDA\xC9\xCF\xB4\xAB\xB7\xD6\xCA\xFD\xA1\xAD\xA1\xAD"); // NET_MESSAGE_SCOREUP_SERVER_ACCESS
static_assert(gameText[131] == "\xB7\xD6\xCA\xFD\xC9\xCF\xB4\xAB\xCA\xA7\xB0\xDC\xA1\xA3"); // NET_MESSAGE_SCOREUP_ERROR_UPLOAD
static_assert(gameText[132] == "\xD5\xFD\xD4\xDA\xB6\xC1\xC8\xA1"); // NET_MESSAGE_RANKING_GET
static_assert(gameText[133] == "\xD5\xFD\xD4\xDA\xBC\xEC\xB2\xE9\xD3\xEB\xB6\xD4\xB7\xBD\xB5\xC4\xC1\xAC\xBD\xD3\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2\xA1\xA3"); // NET_MESSAGE_CONNECT_CHECK
struct TextRow { std::string_view value[3]; };
inline constexpr TextRow strings[] = {
    {{"\x25\x73\x0A\x0A\x91\xB1\x8D\x73\x82\xB5\x82\xDC\x82\xB7\x82\xA9\x81\x48", "\x25\x73\x0A\x0A\x43\x6F\x6E\x74\x69\x6E\x75\x65\x3F", "\x25\x73\x0A\x0A\xCA\xC7\xB7\xF1\xBC\xCC\xD0\xF8\xA3\xBF"}},
    {{"\x83\x47\x83\x89\x81\x5B", "\x45\x72\x72\x6F\x72", "\xB4\xED\xCE\xF3"}},
    {{"\x83\x7D\x83\x62\x83\x60\x83\x93\x83\x4F\x92\x86", "\x4D\x61\x74\x63\x68\x69\x6E\x67", "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4"}},
    {{"\x83\x7D\x83\x62\x83\x60\x83\x93\x83\x4F\x92\x86\x81\x45", "\x4D\x61\x74\x63\x68\x69\x6E\x67\x2E", "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4\x2E"}},
    {{"\x83\x7D\x83\x62\x83\x60\x83\x93\x83\x4F\x92\x86\x81\x45\x81\x45", "\x4D\x61\x74\x63\x68\x69\x6E\x67\x2E\x2E", "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4\x2E\x2E"}},
    {{"\x83\x7D\x83\x62\x83\x60\x83\x93\x83\x4F\x92\x86\x81\x45\x81\x45\x81\x45", "\x4D\x61\x74\x63\x68\x69\x6E\x67\x2E\x2E\x2E", "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4\x2E\x2E\x2E"}},
    {{"\x91\x8A\x8E\xE8\x82\xC6\x82\xCC\x92\xCA\x90\x4D\x8F\xF3\x91\xD4\x82\xF0\x8A\x6D\x94\x46\x82\xB5\x82\xC4\x82\xA2\x82\xDC\x82\xB7\x81\x42\x82\xB5\x82\xCE\x82\xE7\x82\xAD\x82\xA8\x91\xD2\x82\xBF\x82\xAD\x82\xBE\x82\xB3\x82\xA2", "\x43\x68\x65\x63\x6B\x69\x6E\x67\x20\x63\x6F\x6E\x6E\x65\x63\x74\x69\x6F\x6E\x20\x77\x69\x74\x68\x20\x6F\x70\x70\x6F\x6E\x65\x6E\x74\x2E\x20\x50\x6C\x65\x61\x73\x65\x20\x77\x61\x69\x74", "\xD5\xFD\xD4\xDA\xC8\xB7\xC8\xCF\xD3\xEB\xB6\xD4\xCA\xD6\xB5\xC4\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2"}},
    {{"\x91\x8A\x8E\xE8\x82\xC6\x82\xCC\x92\xCA\x90\x4D\x8F\xF3\x91\xD4\x82\xF0\x8A\x6D\x94\x46\x82\xB5\x82\xC4\x82\xA2\x82\xDC\x82\xB7\x81\x42\x82\xB5\x82\xCE\x82\xE7\x82\xAD\x82\xA8\x91\xD2\x82\xBF\x82\xAD\x82\xBE\x82\xB3\x82\xA2\x81\x45", "\x43\x68\x65\x63\x6B\x69\x6E\x67\x20\x63\x6F\x6E\x6E\x65\x63\x74\x69\x6F\x6E\x20\x77\x69\x74\x68\x20\x6F\x70\x70\x6F\x6E\x65\x6E\x74\x2E\x20\x50\x6C\x65\x61\x73\x65\x20\x77\x61\x69\x74\x2E", "\xD5\xFD\xD4\xDA\xC8\xB7\xC8\xCF\xD3\xEB\xB6\xD4\xCA\xD6\xB5\xC4\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2\x2E"}},
    {{"\x91\x8A\x8E\xE8\x82\xC6\x82\xCC\x92\xCA\x90\x4D\x8F\xF3\x91\xD4\x82\xF0\x8A\x6D\x94\x46\x82\xB5\x82\xC4\x82\xA2\x82\xDC\x82\xB7\x81\x42\x82\xB5\x82\xCE\x82\xE7\x82\xAD\x82\xA8\x91\xD2\x82\xBF\x82\xAD\x82\xBE\x82\xB3\x82\xA2\x81\x45\x81\x45", "\x43\x68\x65\x63\x6B\x69\x6E\x67\x20\x63\x6F\x6E\x6E\x65\x63\x74\x69\x6F\x6E\x20\x77\x69\x74\x68\x20\x6F\x70\x70\x6F\x6E\x65\x6E\x74\x2E\x20\x50\x6C\x65\x61\x73\x65\x20\x77\x61\x69\x74\x2E\x2E", "\xD5\xFD\xD4\xDA\xC8\xB7\xC8\xCF\xD3\xEB\xB6\xD4\xCA\xD6\xB5\xC4\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2\x2E\x2E"}},
    {{"\x91\x8A\x8E\xE8\x82\xC6\x82\xCC\x92\xCA\x90\x4D\x8F\xF3\x91\xD4\x82\xF0\x8A\x6D\x94\x46\x82\xB5\x82\xC4\x82\xA2\x82\xDC\x82\xB7\x81\x42\x82\xB5\x82\xCE\x82\xE7\x82\xAD\x82\xA8\x91\xD2\x82\xBF\x82\xAD\x82\xBE\x82\xB3\x82\xA2\x81\x45\x81\x45\x81\x45", "\x43\x68\x65\x63\x6B\x69\x6E\x67\x20\x63\x6F\x6E\x6E\x65\x63\x74\x69\x6F\x6E\x20\x77\x69\x74\x68\x20\x6F\x70\x70\x6F\x6E\x65\x6E\x74\x2E\x20\x50\x6C\x65\x61\x73\x65\x20\x77\x61\x69\x74\x2E\x2E\x2E", "\xD5\xFD\xD4\xDA\xC8\xB7\xC8\xCF\xD3\xEB\xB6\xD4\xCA\xD6\xB5\xC4\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2\x2E\x2E\x2E"}},
    {{"\x83\x51\x81\x5B\x83\x80\x82\xF0\x8F\x49\x97\xB9\x82\xB5\x82\xDC\x82\xB7\x81\x41\x82\xE6\x82\xEB\x82\xB5\x82\xA2\x82\xC5\x82\xB7\x82\xA9\x81\x48", "\x51\x75\x69\x74\x20\x74\x68\x65\x20\x67\x61\x6D\x65\x3F", "\xC8\xB7\xB6\xA8\xD2\xAA\xCD\xCB\xB3\xF6\xD3\xCE\xCF\xB7\xC2\xF0\xA3\xBF"}},
    {{"\x83\x5E\x83\x43\x83\x67\x83\x8B\x89\xE6\x96\xCA\x82\xD6\x96\xDF\x82\xE8\x82\xDC\x82\xB7\x81\x41\x82\xE6\x82\xEB\x82\xB5\x82\xA2\x82\xC5\x82\xB7\x82\xA9\x81\x48", "\x52\x65\x74\x75\x72\x6E\x20\x74\x6F\x20\x74\x68\x65\x20\x74\x69\x74\x6C\x65\x20\x73\x63\x72\x65\x65\x6E\x3F", "\xC8\xB7\xB6\xA8\xD2\xAA\xB7\xB5\xBB\xD8\xB1\xEA\xCC\xE2\xBB\xAD\xC3\xE6\xC2\xF0\xA3\xBF"}},
    {{"\x56\x2D\x53\x79\x6E\x63\x95\xCF\x8D\x58\x82\xCC\x94\xBD\x89\x66\x82\xCC\x82\xBD\x82\xDF\x82\xC9\x83\x51\x81\x5B\x83\x80\x82\xF0\x8D\xC4\x8B\x4E\x93\xAE\x82\xB5\x82\xC4\x82\xE6\x82\xEB\x82\xB5\x82\xA2\x82\xC5\x82\xB7\x82\xA9\x81\x48", "\x52\x65\x73\x74\x61\x72\x74\x20\x74\x68\x65\x20\x67\x61\x6D\x65\x20\x74\x6F\x20\x61\x70\x70\x6C\x79\x20\x74\x68\x65\x20\x56\x2D\x53\x79\x6E\x63\x20\x63\x68\x61\x6E\x67\x65\x3F", "\xCE\xAA\xCA\xB9\xB4\xB9\xD6\xB1\xCD\xAC\xB2\xBD\xC9\xE8\xD6\xC3\xC9\xFA\xD0\xA7\xA3\xAC\xCA\xC7\xB7\xF1\xD6\xD8\xC6\xF4\xD3\xCE\xCF\xB7\xA3\xBF"}},
    {{"\x83\x51\x81\x5B\x83\x80\x82\xF0\x8F\x49\x97\xB9\x82\xB5\x82\xDC\x82\xB7\x81\x41\x82\xE6\x82\xEB\x82\xB5\x82\xA2\x82\xC5\x82\xB7\x82\xA9\x81\x48", "\x51\x75\x69\x74\x20\x74\x68\x65\x20\x67\x61\x6D\x65\x3F", "\xC8\xB7\xB6\xA8\xD2\xAA\xCD\xCB\xB3\xF6\xD3\xCE\xCF\xB7\xC2\xF0\xA3\xBF"}},
    {{"\x20\x81\x75\x83\x74\x83\x48\x83\x8B\x83\x5F\x82\xAA\x91\xB6\x8D\xDD\x82\xB5\x82\xDC\x82\xB9\x82\xF1\x81\x76", "\x20\x5B\x46\x6F\x6C\x64\x65\x72\x20\x6E\x6F\x74\x20\x66\x6F\x75\x6E\x64\x5D", "\x20\xA1\xB8\xCE\xC4\xBC\xFE\xBC\xD0\xB2\xBB\xB4\xE6\xD4\xDA\xA1\xB9"}},
    {{"\x20\x81\x75\x83\x8A\x83\x76\x83\x8C\x83\x43\x83\x74\x83\x40\x83\x43\x83\x8B\x82\xAA\x91\xB6\x8D\xDD\x82\xB5\x82\xDC\x82\xB9\x82\xF1\x81\x76", "\x20\x5B\x52\x65\x70\x6C\x61\x79\x20\x66\x69\x6C\x65\x20\x6E\x6F\x74\x20\x66\x6F\x75\x6E\x64\x5D", "\x20\xA1\xB8\xC2\xBC\xCF\xF1\xCE\xC4\xBC\xFE\xB2\xBB\xB4\xE6\xD4\xDA\xA1\xB9"}},
    {{"\x83\x56\x83\x49\x83\x93", "\x53\x69\x6F\x6E", "\xD7\xCF\xD4\xB7"}},
    {{"\x83\x41\x83\x8B\x83\x4E\x83\x46\x83\x43\x83\x68", "\x41\x72\x63\x75\x65\x69\x64", "\xB0\xAE\xB6\xFB\xBF\xFC\xCC\xD8"}},
    {{"\x83\x56\x83\x47\x83\x8B", "\x43\x69\x65\x6C", "\xCF\xA3\xD2\xAE\xB6\xFB"}},
    {{"\x89\x93\x96\xEC\x8F\x48\x97\x74", "\x41\x6B\x69\x68\x61\x20\x54\x6F\x68\x6E\x6F", "\xD4\xB6\xD2\xB0\xC7\xEF\xD2\xB6"}},
    {{"\xE3\xC5\x90\x89", "\x48\x69\x73\x75\x69", "\xF4\xE4\xB4\xE4"}},
    {{"\xE0\xE6\xE0\xDF", "\x4B\x6F\x68\x61\x6B\x75", "\xE7\xFA\xE7\xEA"}},
    {{"\xE3\xC5\x90\x89\x81\x95\xE0\xE6\xE0\xDF", "\x48\x69\x73\x75\x69\x20\x26\x20\x4B\x6F\x68\x61\x6B\x75", "\xF4\xE4\xB4\xE4\xA3\xA6\xE7\xFA\xE7\xEA"}},
    {{"\x89\x93\x96\xEC\x8E\x75\x8B\x4D", "\x53\x68\x69\x6B\x69\x20\x54\x6F\x68\x6E\x6F", "\xD4\xB6\xD2\xB0\xD6\xBE\xB9\xF3"}},
    {{"\x97\x4C\x8A\xD4\x93\x73\x8C\xC3", "\x4D\x69\x79\x61\x6B\x6F\x20\x41\x72\x69\x6D\x61", "\xD3\xD0\xBC\xE4\xB6\xBC\xB9\xC5"}},
    {{"\x83\x8F\x83\x89\x83\x4C\x83\x41\x82\xCC\x96\xE9", "\x57\x61\x6C\x6C\x61\x63\x68\x69\x61", "\xCD\xDF\xC0\xAD\xC6\xEB\xD1\xC7\xD6\xAE\xD2\xB9"}},
    {{"\x83\x6C\x83\x8D\x81\x45\x83\x4A\x83\x49\x83\x58", "\x4E\x72\x76\x6E\x71\x73\x72\x20\x43\x68\x61\x6F\x73", "\xC4\xE1\xC2\xBB\xA1\xA4\xBF\xA8\xB0\xC2\xCB\xB9"}},
    {{"\x8B\x7A\x8C\x8C\x8B\x53\x83\x56\x83\x49\x83\x93", "\x56\x61\x6D\x70\x69\x72\x65\x20\x53\x69\x6F\x6E", "\xCE\xFC\xD1\xAA\xB9\xED\xD7\xCF\xD4\xB7"}},
    {{"\x96\x5C\x91\x96\x83\x41\x83\x8B\x83\x4E\x83\x46\x83\x43\x83\x68", "\x52\x65\x64\x20\x41\x72\x63\x75\x65\x69\x64", "\xB1\xA9\xD7\xDF\xB0\xAE\xB6\xFB\xBF\xFC\xCC\xD8"}},
    {{"\x90\xD4\x8E\xE5\x8F\x48\x97\x74", "\x56\x65\x72\x6D\x69\x6C\x69\x6F\x6E\x20\x41\x6B\x69\x68\x61", "\xB3\xE0\xD6\xF7\xC7\xEF\xD2\xB6"}},
    {{"\x83\x81\x83\x4A\x83\x71\x83\x58\x83\x43", "\x4D\x65\x63\x68\x2D\x48\x69\x73\x75\x69", "\xBB\xFA\xD0\xB5\xF4\xE4\xB4\xE4"}},
    {{"\x8E\xB5\x96\xE9\x8E\x75\x8B\x4D", "\x53\x68\x69\x6B\x69\x20\x4E\x61\x6E\x61\x79\x61", "\xC6\xDF\xD2\xB9\xD6\xBE\xB9\xF3"}},
    {{"\x8B\x7C\x92\xCB\x82\xB3\x82\xC2\x82\xAB", "\x53\x61\x74\x73\x75\x6B\x69\x20\x59\x75\x6D\x69\x7A\x75\x6B\x61", "\xB9\xAD\xDA\xA3\xCE\xE5\xD4\xC2"}},
    {{"\x83\x8C\x83\x93", "\x4C\x65\x6E", "\xC1\xAB"}},
    {{"\x8A\xAE\x91\x53\x95\x90\x91\x95\x83\x56\x83\x47\x83\x8B", "\x50\x6F\x77\x65\x72\x65\x64\x20\x43\x69\x65\x6C", "\xCD\xEA\xC8\xAB\xCE\xE4\xD7\xB0\xCF\xA3\xD2\xAE\xB6\xFB"}},
    {{"\x83\x6C\x83\x52\x83\x41\x83\x8B\x83\x4E", "\x4E\x65\x63\x6F\x2D\x41\x72\x63", "\xC3\xA8\xBC\xA7"}},
    {{"\x91\x93\x8D\xE8\x90\xC2\x8E\x71", "\x41\x6F\x6B\x6F\x20\x41\x6F\x7A\x61\x6B\x69", "\xB2\xD4\xC6\xE9\xC7\xE0\xD7\xD3"}},
    {{"\x94\x92\x83\x8C\x83\x93", "\x57\x68\x69\x74\x65\x20\x4C\x65\x6E", "\xB0\xD7\xC1\xAB"}},
    {{"\x83\x6C\x83\x52\x83\x41\x83\x8B\x83\x4E\x81\x45\x83\x4A\x83\x49\x83\x58", "\x4E\x65\x63\x6F\x2D\x41\x72\x63\x20\x43\x68\x61\x6F\x73", "\xBB\xEC\xE3\xE7\xC3\xA8\xBC\xA7"}},
    {{"\xE7\x61\x8A\xD4\x8D\x67\x96\x80", "\x4B\x6F\x75\x6D\x61\x20\x4B\x69\x73\x68\x69\x6D\x61", "\xD4\xFE\xBC\xE4\xBA\xEC\xC4\xA6"}},
    {{"\x89\x93\x96\xEC\x8F\x48\x97\x74\x81\x69\x90\xA7\x95\x9E\x81\x6A", "\x41\x6B\x69\x68\x61\x20\x54\x6F\x68\x6E\x6F\x20\x28\x55\x6E\x69\x66\x6F\x72\x6D\x29", "\xD4\xB6\xD2\xB0\xC7\xEF\xD2\xB6\xA3\xA8\xD6\xC6\xB7\xFE\xA3\xA9"}},
    {{"\x83\x8A\x81\x5B\x83\x59\x83\x6F\x83\x43\x83\x74\x83\x46", "\x52\x69\x65\x73\x62\x79\x66\x65", "\xC0\xF2\xD7\xC8\xB0\xDD\xEC\xB3"}},
    {{"\x83\x8D\x83\x41", "\x52\x6F\x61", "\xC2\xDE\xD1\xC7"}},
    {{"\x83\x6C\x83\x52\x81\x95\x83\x81\x83\x4A\x83\x71\x83\x58\x83\x43", "\x4E\x65\x63\x6F\x20\x26\x20\x4D\x65\x63\x68\x2D\x48\x69\x73\x75\x69", "\xC3\xA8\xBC\xA7\xA3\xA6\xBB\xFA\xD0\xB5\xF4\xE4\xB4\xE4"}},
    {{"\xE0\xE6\xE0\xDF\x81\x95\x83\x81\x83\x4A\x83\x71\x83\x58\x83\x43", "\x4B\x6F\x68\x61\x6B\x75\x20\x26\x20\x4D\x65\x63\x68\x2D\x48\x69\x73\x75\x69", "\xE7\xFA\xE7\xEA\xA3\xA6\xBB\xFA\xD0\xB5\xF4\xE4\xB4\xE4"}},
    {{"\x97\xBC\x8B\x56\x8E\xAE", "\x53\x68\x69\x6B\x69\x20\x52\x79\x6F\x75\x67\x69", "\xC1\xBD\xD2\xC7\xCA\xBD"}},
    {{"\x90\x5E\x91\x63\x83\x41\x83\x8B\x83\x4E\x83\x46\x83\x43\x83\x68", "\x41\x72\x63\x68\x65\x74\x79\x70\x65\x3A\x20\x45\x61\x72\x74\x68", "\xD5\xE6\xD7\xE6\xB0\xAE\xB6\xFB\xBF\xFC\xCC\xD8"}},
    {{"\x95\x73\x96\xBE\x82\xC8\x83\x4C\x83\x83\x83\x89\x83\x4E\x83\x5E\x81\x5B", "\x55\x6E\x6B\x6E\x6F\x77\x6E\x20\x63\x68\x61\x72\x61\x63\x74\x65\x72", "\xCE\xB4\xD6\xAA\xBD\xC7\xC9\xAB"}},
    {{"\x95\x73\x96\xBE\x82\xC8\x83\x4C\x83\x83\x83\x89\x83\x4E\x83\x5E\x81\x5B", "\x55\x6E\x6B\x6E\x6F\x77\x6E\x20\x63\x68\x61\x72\x61\x63\x74\x65\x72", "\xCE\xB4\xD6\xAA\xBD\xC7\xC9\xAB"}},
    {{"\x83\x8A\x83\x76\x83\x8C\x83\x43\x83\x74\x83\x40\x83\x43\x83\x8B\x82\xCC\x83\x6F\x81\x5B\x83\x57\x83\x87\x83\x93\x82\xAA\x88\xE1\x82\xA2\x82\xDC\x82\xB7", "\x49\x6E\x63\x6F\x6D\x70\x61\x74\x69\x62\x6C\x65\x20\x72\x65\x70\x6C\x61\x79\x20\x76\x65\x72\x73\x69\x6F\x6E", "\xC2\xBC\xCF\xF1\xCE\xC4\xBC\xFE\xB0\xE6\xB1\xBE\xB2\xBB\xC6\xA5\xC5\xE4"}},
    {{"\x90\x65\x83\x74\x83\x48\x83\x8B\x83\x5F\x82\xAA\x91\xB6\x8D\xDD\x82\xB5\x82\xDC\x82\xB9\x82\xF1\x81\x41\x88\xEA\x93\x78\x83\x74\x83\x40\x83\x43\x83\x8B\x83\x81\x83\x6A\x83\x85\x81\x5B\x82\xF0\x8F\x49\x97\xB9\x82\xB3\x82\xB9\x82\xC4\x82\xAD\x82\xBE\x82\xB3\x82\xA2", "\x50\x61\x72\x65\x6E\x74\x20\x66\x6F\x6C\x64\x65\x72\x20\x6E\x6F\x74\x20\x66\x6F\x75\x6E\x64\x2E\x20\x43\x6C\x6F\x73\x65\x20\x74\x68\x65\x20\x66\x69\x6C\x65\x20\x6D\x65\x6E\x75\x20\x66\x69\x72\x73\x74\x2E", "\xC9\xCF\xBC\xB6\xCE\xC4\xBC\xFE\xBC\xD0\xB2\xBB\xB4\xE6\xD4\xDA\xA3\xAC\xC7\xEB\xCF\xC8\xB9\xD8\xB1\xD5\xCE\xC4\xBC\xFE\xB2\xCB\xB5\xA5"}},
    {{"\x83\x74\x83\x48\x83\x8B\x83\x5F\x82\xAA\x91\xB6\x8D\xDD\x82\xB5\x82\xDC\x82\xB9\x82\xF1", "\x46\x6F\x6C\x64\x65\x72\x20\x6E\x6F\x74\x20\x66\x6F\x75\x6E\x64", "\xCE\xC4\xBC\xFE\xBC\xD0\xB2\xBB\xB4\xE6\xD4\xDA"}},
    {{"\x83\x74\x83\x40\x83\x43\x83\x8B\x82\xAA\x91\xB6\x8D\xDD\x82\xB5\x82\xC8\x82\xA2\x82\xA9\x81\x41\x95\x73\x96\xBE\x82\xC8\x83\x74\x83\x40\x83\x43\x83\x8B\x82\xC5\x82\xB7", "\x4D\x69\x73\x73\x69\x6E\x67\x20\x6F\x72\x20\x75\x6E\x72\x65\x63\x6F\x67\x6E\x69\x7A\x65\x64\x20\x66\x69\x6C\x65", "\xCE\xC4\xBC\xFE\xB2\xBB\xB4\xE6\xD4\xDA\xBB\xF2\xCE\xAA\xCE\xB4\xD6\xAA\xCE\xC4\xBC\xFE"}},
    {{"\x88\xEA\x82\xC2\x8F\xE3\x82\xCC\x83\x74\x83\x48\x83\x8B\x83\x5F\x82\xD6", "\x47\x6F\x20\x75\x70\x20\x6F\x6E\x65\x20\x66\x6F\x6C\x64\x65\x72", "\xB7\xB5\xBB\xD8\xC9\xCF\xD2\xBB\xBC\xB6\xCE\xC4\xBC\xFE\xBC\xD0"}},
    {{"\x83\x8A\x83\x76\x83\x8C\x83\x43\x83\x74\x83\x40\x83\x43\x83\x8B\x82\xCC\x83\x54\x83\x43\x83\x59\x82\xAA\x91\xE5\x82\xAB\x82\xB7\x82\xAC\x82\xE9", "\x52\x65\x70\x6C\x61\x79\x20\x66\x69\x6C\x65\x20\x74\x6F\x6F\x20\x6C\x61\x72\x67\x65", "\xC2\xBC\xCF\xF1\xCE\xC4\xBC\xFE\xCC\xE5\xBB\xFD\xB9\xFD\xB4\xF3"}},
    {{"\x20\x8B\x4E\x93\xAE\x83\x81\x83\x6A\x83\x85\x81\x5B", "\x20\x53\x74\x61\x72\x74\x75\x70\x20\x4D\x65\x6E\x75", "\x20\xC6\xF4\xB6\xAF\xB2\xCB\xB5\xA5"}},
    {{"\x42\x47\x83\x66\x81\x5B\x83\x5E\x82\xAA\x90\xB3\x8F\xED\x82\xC9\x93\x57\x8A\x4A\x82\xC5\x82\xAB\x82\xDC\x82\xB9\x82\xF1\x81\x41\x83\x66\x81\x5B\x83\x5E\x82\xCC\x83\x6F\x81\x5B\x83\x57\x83\x87\x83\x93\x82\xAA\x8C\xC3\x82\xA2\x89\xC2\x94\x5C\x90\xAB\x82\xAA\x82\xA0\x82\xE8\x82\xDC\x82\xB7", "\x43\x6F\x75\x6C\x64\x20\x6E\x6F\x74\x20\x75\x6E\x70\x61\x63\x6B\x20\x62\x61\x63\x6B\x67\x72\x6F\x75\x6E\x64\x20\x64\x61\x74\x61\x2E\x20\x49\x74\x20\x6D\x61\x79\x20\x62\x65\x20\x6F\x75\x74\x20\x6F\x66\x20\x64\x61\x74\x65\x2E", "\xCE\xDE\xB7\xA8\xD5\xFD\xB3\xA3\xD5\xB9\xBF\xAA\xB1\xB3\xBE\xB0\xCA\xFD\xBE\xDD\xA3\xAC\xCA\xFD\xBE\xDD\xB0\xE6\xB1\xBE\xBF\xC9\xC4\xDC\xB9\xFD\xBE\xC9"}},
    {{"\x44\x69\x72\x65\x63\x74\x33\x44\x83\x49\x83\x75\x83\x57\x83\x46\x83\x4E\x83\x67\x82\xAA\x8D\xEC\x90\xAC\x82\xC5\x82\xAB\x82\xDC\x82\xB9\x82\xF1\x82\xC5\x82\xB5\x82\xBD", "\x43\x6F\x75\x6C\x64\x20\x6E\x6F\x74\x20\x63\x72\x65\x61\x74\x65\x20\x61\x20\x44\x69\x72\x65\x63\x74\x33\x44\x20\x6F\x62\x6A\x65\x63\x74\x2E", "\xCE\xDE\xB7\xA8\xB4\xB4\xBD\xA8\x20\x44\x69\x72\x65\x63\x74\x33\x44\x20\xB6\xD4\xCF\xF3"}},
    {{"\x83\x66\x83\x42\x83\x58\x83\x76\x83\x8C\x83\x43\x83\x41\x83\x5F\x83\x76\x83\x5E\x8F\xEE\x95\xF1\x82\xAA\x8E\xE6\x93\xBE\x82\xC5\x82\xAB\x82\xDC\x82\xB9\x82\xF1", "\x43\x6F\x75\x6C\x64\x20\x6E\x6F\x74\x20\x72\x65\x74\x72\x69\x65\x76\x65\x20\x64\x69\x73\x70\x6C\x61\x79\x20\x61\x64\x61\x70\x74\x65\x72\x20\x69\x6E\x66\x6F\x72\x6D\x61\x74\x69\x6F\x6E\x2E", "\xCE\xDE\xB7\xA8\xBB\xF1\xC8\xA1\xCF\xD4\xCA\xBE\xCA\xCA\xC5\xE4\xC6\xF7\xD0\xC5\xCF\xA2"}},
    {{"\x82\xB1\x82\xCC\x8A\xC2\x8B\xAB\x82\xC5\x82\xCD\x44\x69\x72\x65\x63\x74\x33\x44\x82\xAA\x8E\x67\x97\x70\x82\xC5\x82\xAB\x82\xDC\x82\xB9\x82\xF1", "\x44\x69\x72\x65\x63\x74\x33\x44\x20\x69\x73\x20\x75\x6E\x61\x76\x61\x69\x6C\x61\x62\x6C\x65\x20\x6F\x6E\x20\x74\x68\x69\x73\x20\x73\x79\x73\x74\x65\x6D\x2E", "\xB5\xB1\xC7\xB0\xBB\xB7\xBE\xB3\xCE\xDE\xB7\xA8\xCA\xB9\xD3\xC3\x20\x44\x69\x72\x65\x63\x74\x33\x44"}},
};
static_assert(windowsText[0].operand == 0x005A45 && windowsText[0].literal == 0x181F1C && windowsText[0].use == TextUse::Format && windowsText[0].stockLength == 0 && strings[0].value[1] == windowsText[0].eng && strings[0].value[2] == windowsText[0].zh);
static_assert(windowsText[1].operand == 0x005A69 && windowsText[1].literal == 0x181F30 && windowsText[1].use == TextUse::Caption && windowsText[1].stockLength == 0 && strings[1].value[1] == windowsText[1].eng && strings[1].value[2] == windowsText[1].zh);
static_assert(windowsText[2].operand == 0x05EF36 && windowsText[2].literal == 0x185654 && windowsText[2].use == TextUse::Counted && windowsText[2].stockLength == 12 && strings[2].value[1] == windowsText[2].eng && strings[2].value[2] == windowsText[2].zh);
static_assert(windowsText[3].operand == 0x05EF42 && windowsText[3].literal == 0x185644 && windowsText[3].use == TextUse::Counted && windowsText[3].stockLength == 14 && strings[3].value[1] == windowsText[3].eng && strings[3].value[2] == windowsText[3].zh);
static_assert(windowsText[4].operand == 0x05EF54 && windowsText[4].literal == 0x185630 && windowsText[4].use == TextUse::Counted && windowsText[4].stockLength == 16 && strings[4].value[1] == windowsText[4].eng && strings[4].value[2] == windowsText[4].zh);
static_assert(windowsText[5].operand == 0x05EF66 && windowsText[5].literal == 0x185670 && windowsText[5].use == TextUse::Counted && windowsText[5].stockLength == 18 && strings[5].value[1] == windowsText[5].eng && strings[5].value[2] == windowsText[5].zh);
static_assert(windowsText[6].operand == 0x07E9DD && windowsText[6].literal == 0x1865B8 && windowsText[6].use == TextUse::Counted && windowsText[6].stockLength == 56 && strings[6].value[1] == windowsText[6].eng && strings[6].value[2] == windowsText[6].zh);
static_assert(windowsText[7].operand == 0x07E9E9 && windowsText[7].literal == 0x1865F4 && windowsText[7].use == TextUse::Counted && windowsText[7].stockLength == 58 && strings[7].value[1] == windowsText[7].eng && strings[7].value[2] == windowsText[7].zh);
static_assert(windowsText[8].operand == 0x07E9F8 && windowsText[8].literal == 0x186630 && windowsText[8].use == TextUse::Counted && windowsText[8].stockLength == 60 && strings[8].value[1] == windowsText[8].eng && strings[8].value[2] == windowsText[8].zh);
static_assert(windowsText[9].operand == 0x07EA0A && windowsText[9].literal == 0x186670 && windowsText[9].use == TextUse::Counted && windowsText[9].stockLength == 62 && strings[9].value[1] == windowsText[9].eng && strings[9].value[2] == windowsText[9].zh);
static_assert(windowsText[10].operand == 0x085084 && windowsText[10].literal == 0x1869A8 && windowsText[10].use == TextUse::Prompt && windowsText[10].stockLength == 0 && strings[10].value[1] == windowsText[10].eng && strings[10].value[2] == windowsText[10].zh);
static_assert(windowsText[11].operand == 0x0850A7 && windowsText[11].literal == 0x186930 && windowsText[11].use == TextUse::Prompt && windowsText[11].stockLength == 0 && strings[11].value[1] == windowsText[11].eng && strings[11].value[2] == windowsText[11].zh);
static_assert(windowsText[12].operand == 0x089B30 && windowsText[12].literal == 0x186EEC && windowsText[12].use == TextUse::Prompt && windowsText[12].stockLength == 0 && strings[12].value[1] == windowsText[12].eng && strings[12].value[2] == windowsText[12].zh);
static_assert(windowsText[13].operand == 0x091499 && windowsText[13].literal == 0x1869A8 && windowsText[13].use == TextUse::Prompt && windowsText[13].stockLength == 0 && strings[13].value[1] == windowsText[13].eng && strings[13].value[2] == windowsText[13].zh);
static_assert(windowsText[14].operand == 0x096962 && windowsText[14].literal == 0x187450 && windowsText[14].use == TextUse::Counted && windowsText[14].stockLength == 27 && strings[14].value[1] == windowsText[14].eng && strings[14].value[2] == windowsText[14].zh);
static_assert(windowsText[15].operand == 0x096970 && windowsText[15].literal == 0x187404 && windowsText[15].use == TextUse::Counted && windowsText[15].stockLength == 35 && strings[15].value[1] == windowsText[15].eng && strings[15].value[2] == windowsText[15].zh);
static_assert(windowsText[16].operand == 0x096AFF && windowsText[16].literal == 0x18742C && windowsText[16].use == TextUse::Counted && windowsText[16].stockLength == 6 && strings[16].value[1] == windowsText[16].eng && strings[16].value[2] == windowsText[16].zh);
static_assert(windowsText[17].operand == 0x096B64 && windowsText[17].literal == 0x1874AC && windowsText[17].use == TextUse::Counted && windowsText[17].stockLength == 12 && strings[17].value[1] == windowsText[17].eng && strings[17].value[2] == windowsText[17].zh);
static_assert(windowsText[18].operand == 0x096BC6 && windowsText[18].literal == 0x1874A4 && windowsText[18].use == TextUse::Counted && windowsText[18].stockLength == 6 && strings[18].value[1] == windowsText[18].eng && strings[18].value[2] == windowsText[18].zh);
static_assert(windowsText[19].operand == 0x096C28 && windowsText[19].literal == 0x1874BC && windowsText[19].use == TextUse::Counted && windowsText[19].stockLength == 8 && strings[19].value[1] == windowsText[19].eng && strings[19].value[2] == windowsText[19].zh);
static_assert(windowsText[20].operand == 0x096C8A && windowsText[20].literal == 0x18747C && windowsText[20].use == TextUse::Counted && windowsText[20].stockLength == 4 && strings[20].value[1] == windowsText[20].eng && strings[20].value[2] == windowsText[20].zh);
static_assert(windowsText[21].operand == 0x096CEC && windowsText[21].literal == 0x187474 && windowsText[21].use == TextUse::Counted && windowsText[21].stockLength == 4 && strings[21].value[1] == windowsText[21].eng && strings[21].value[2] == windowsText[21].zh);
static_assert(windowsText[22].operand == 0x096D4E && windowsText[22].literal == 0x187484 && windowsText[22].use == TextUse::Counted && windowsText[22].stockLength == 10 && strings[22].value[1] == windowsText[22].eng && strings[22].value[2] == windowsText[22].zh);
static_assert(windowsText[23].operand == 0x096DB0 && windowsText[23].literal == 0x187500 && windowsText[23].use == TextUse::Counted && windowsText[23].stockLength == 8 && strings[23].value[1] == windowsText[23].eng && strings[23].value[2] == windowsText[23].zh);
static_assert(windowsText[24].operand == 0x096E12 && windowsText[24].literal == 0x187514 && windowsText[24].use == TextUse::Counted && windowsText[24].stockLength == 8 && strings[24].value[1] == windowsText[24].eng && strings[24].value[2] == windowsText[24].zh);
static_assert(windowsText[25].operand == 0x096E74 && windowsText[25].literal == 0x1874D0 && windowsText[25].use == TextUse::Counted && windowsText[25].stockLength == 12 && strings[25].value[1] == windowsText[25].eng && strings[25].value[2] == windowsText[25].zh);
static_assert(windowsText[26].operand == 0x096ED6 && windowsText[26].literal == 0x1874E8 && windowsText[26].use == TextUse::Counted && windowsText[26].stockLength == 12 && strings[26].value[1] == windowsText[26].eng && strings[26].value[2] == windowsText[26].zh);
static_assert(windowsText[27].operand == 0x096F38 && windowsText[27].literal == 0x187554 && windowsText[27].use == TextUse::Counted && windowsText[27].stockLength == 12 && strings[27].value[1] == windowsText[27].eng && strings[27].value[2] == windowsText[27].zh);
static_assert(windowsText[28].operand == 0x096F9A && windowsText[28].literal == 0x18756C && windowsText[28].use == TextUse::Counted && windowsText[28].stockLength == 16 && strings[28].value[1] == windowsText[28].eng && strings[28].value[2] == windowsText[28].zh);
static_assert(windowsText[29].operand == 0x096FFC && windowsText[29].literal == 0x187528 && windowsText[29].use == TextUse::Counted && windowsText[29].stockLength == 8 && strings[29].value[1] == windowsText[29].eng && strings[29].value[2] == windowsText[29].zh);
static_assert(windowsText[30].operand == 0x09705E && windowsText[30].literal == 0x187540 && windowsText[30].use == TextUse::Counted && windowsText[30].stockLength == 10 && strings[30].value[1] == windowsText[30].eng && strings[30].value[2] == windowsText[30].zh);
static_assert(windowsText[31].operand == 0x0970C0 && windowsText[31].literal == 0x1875B0 && windowsText[31].use == TextUse::Counted && windowsText[31].stockLength == 8 && strings[31].value[1] == windowsText[31].eng && strings[31].value[2] == windowsText[31].zh);
static_assert(windowsText[32].operand == 0x097116 && windowsText[32].literal == 0x1875C4 && windowsText[32].use == TextUse::CString && windowsText[32].stockLength == 0 && strings[32].value[1] == windowsText[32].eng && strings[32].value[2] == windowsText[32].zh);
static_assert(windowsText[33].operand == 0x09713E && windowsText[33].literal == 0x187590 && windowsText[33].use == TextUse::CString && windowsText[33].stockLength == 0 && strings[33].value[1] == windowsText[33].eng && strings[33].value[2] == windowsText[33].zh);
static_assert(windowsText[34].operand == 0x097166 && windowsText[34].literal == 0x1875A0 && windowsText[34].use == TextUse::CString && windowsText[34].stockLength == 0 && strings[34].value[1] == windowsText[34].eng && strings[34].value[2] == windowsText[34].zh);
static_assert(windowsText[35].operand == 0x09718E && windowsText[35].literal == 0x18760C && windowsText[35].use == TextUse::CString && windowsText[35].stockLength == 0 && strings[35].value[1] == windowsText[35].eng && strings[35].value[2] == windowsText[35].zh);
static_assert(windowsText[36].operand == 0x0971B6 && windowsText[36].literal == 0x187620 && windowsText[36].use == TextUse::CString && windowsText[36].stockLength == 0 && strings[36].value[1] == windowsText[36].eng && strings[36].value[2] == windowsText[36].zh);
static_assert(windowsText[37].operand == 0x0971DE && windowsText[37].literal == 0x1875E0 && windowsText[37].use == TextUse::CString && windowsText[37].stockLength == 0 && strings[37].value[1] == windowsText[37].eng && strings[37].value[2] == windowsText[37].zh);
static_assert(windowsText[38].operand == 0x097206 && windowsText[38].literal == 0x1875F0 && windowsText[38].use == TextUse::CString && windowsText[38].stockLength == 0 && strings[38].value[1] == windowsText[38].eng && strings[38].value[2] == windowsText[38].zh);
static_assert(windowsText[39].operand == 0x09722E && windowsText[39].literal == 0x187660 && windowsText[39].use == TextUse::CString && windowsText[39].stockLength == 0 && strings[39].value[1] == windowsText[39].eng && strings[39].value[2] == windowsText[39].zh);
static_assert(windowsText[40].operand == 0x097256 && windowsText[40].literal == 0x187674 && windowsText[40].use == TextUse::CString && windowsText[40].stockLength == 0 && strings[40].value[1] == windowsText[40].eng && strings[40].value[2] == windowsText[40].zh);
static_assert(windowsText[41].operand == 0x09727E && windowsText[41].literal == 0x187630 && windowsText[41].use == TextUse::CString && windowsText[41].stockLength == 0 && strings[41].value[1] == windowsText[41].eng && strings[41].value[2] == windowsText[41].zh);
static_assert(windowsText[42].operand == 0x0972A6 && windowsText[42].literal == 0x187650 && windowsText[42].use == TextUse::CString && windowsText[42].stockLength == 0 && strings[42].value[1] == windowsText[42].eng && strings[42].value[2] == windowsText[42].zh);
static_assert(windowsText[43].operand == 0x0972CE && windowsText[43].literal == 0x1876D0 && windowsText[43].use == TextUse::CString && windowsText[43].stockLength == 0 && strings[43].value[1] == windowsText[43].eng && strings[43].value[2] == windowsText[43].zh);
static_assert(windowsText[44].operand == 0x0972F6 && windowsText[44].literal == 0x1876EC && windowsText[44].use == TextUse::CString && windowsText[44].stockLength == 0 && strings[44].value[1] == windowsText[44].eng && strings[44].value[2] == windowsText[44].zh);
static_assert(windowsText[45].operand == 0x09731E && windowsText[45].literal == 0x187690 && windowsText[45].use == TextUse::CString && windowsText[45].stockLength == 0 && strings[45].value[1] == windowsText[45].eng && strings[45].value[2] == windowsText[45].zh);
static_assert(windowsText[46].operand == 0x097343 && windowsText[46].literal == 0x1876AC && windowsText[46].use == TextUse::CString && windowsText[46].stockLength == 0 && strings[46].value[1] == windowsText[46].eng && strings[46].value[2] == windowsText[46].zh);
static_assert(windowsText[47].operand == 0x097365 && windowsText[47].literal == 0x187698 && windowsText[47].use == TextUse::CString && windowsText[47].stockLength == 0 && strings[47].value[1] == windowsText[47].eng && strings[47].value[2] == windowsText[47].zh);
static_assert(windowsText[48].operand == 0x097865 && windowsText[48].literal == 0x187698 && windowsText[48].use == TextUse::CString && windowsText[48].stockLength == 0 && strings[48].value[1] == windowsText[48].eng && strings[48].value[2] == windowsText[48].zh);
static_assert(windowsText[49].operand == 0x097E13 && windowsText[49].literal == 0x187830 && windowsText[49].use == TextUse::ReplayError && windowsText[49].stockLength == 255 && strings[49].value[1] == windowsText[49].eng && strings[49].value[2] == windowsText[49].zh);
static_assert(windowsText[50].operand == 0x097E3E && windowsText[50].literal == 0x187890 && windowsText[50].use == TextUse::ReplayError && windowsText[50].stockLength == 0 && strings[50].value[1] == windowsText[50].eng && strings[50].value[2] == windowsText[50].zh);
static_assert(windowsText[51].operand == 0x097E45 && windowsText[51].literal == 0x187870 && windowsText[51].use == TextUse::ReplayError && windowsText[51].stockLength == 0 && strings[51].value[1] == windowsText[51].eng && strings[51].value[2] == windowsText[51].zh);
static_assert(windowsText[52].operand == 0x097E52 && windowsText[52].literal == 0x1877E0 && windowsText[52].use == TextUse::ReplayError && windowsText[52].stockLength == 255 && strings[52].value[1] == windowsText[52].eng && strings[52].value[2] == windowsText[52].zh);
static_assert(windowsText[53].operand == 0x098862 && windowsText[53].literal == 0x187900 && windowsText[53].use == TextUse::ReplayError && windowsText[53].stockLength == 0 && strings[53].value[1] == windowsText[53].eng && strings[53].value[2] == windowsText[53].zh);
static_assert(windowsText[54].operand == 0x09DE23 && windowsText[54].literal == 0x187AE4 && windowsText[54].use == TextUse::ReplayError && windowsText[54].stockLength == 0 && strings[54].value[1] == windowsText[54].eng && strings[54].value[2] == windowsText[54].zh);
static_assert(windowsText[55].operand == 0x0F0A7D && windowsText[55].literal == 0x18A0A4 && windowsText[55].use == TextUse::Title && windowsText[55].stockLength == 13 && strings[55].value[1] == windowsText[55].eng && strings[55].value[2] == windowsText[55].zh);
static_assert(windowsText[56].operand == 0x107786 && windowsText[56].literal == 0x18AF08 && windowsText[56].use == TextUse::Error && windowsText[56].stockLength == 0 && strings[56].value[1] == windowsText[56].eng && strings[56].value[2] == windowsText[56].zh);
static_assert(windowsText[57].operand == 0x10EAE6 && windowsText[57].literal == 0x18B14C && windowsText[57].use == TextUse::Error && windowsText[57].stockLength == 0 && strings[57].value[1] == windowsText[57].eng && strings[57].value[2] == windowsText[57].zh);
static_assert(windowsText[58].operand == 0x10EC57 && windowsText[58].literal == 0x18B178 && windowsText[58].use == TextUse::Error && windowsText[58].stockLength == 0 && strings[58].value[1] == windowsText[58].eng && strings[58].value[2] == windowsText[58].zh);
static_assert(windowsText[59].operand == 0x10ED1E && windowsText[59].literal == 0x18B1A4 && windowsText[59].use == TextUse::Error && windowsText[59].stockLength == 0 && strings[59].value[1] == windowsText[59].eng && strings[59].value[2] == windowsText[59].zh);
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
};
inline constexpr unsigned SELECT_LANGUAGEId = 65;
inline constexpr unsigned VS_RETURNId = 36;
inline constexpr unsigned DIFFICULTYId = 38;
inline constexpr unsigned CHARACTER_SELECTId = 86;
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
inline constexpr MenuAliases aliases[3][3] = {
    {aliasesFor(AppLang::Jpn, MenuContext::Settings), aliasesFor(AppLang::Jpn, MenuContext::Binding), aliasesFor(AppLang::Jpn, MenuContext::Training)},
    {aliasesFor(AppLang::Eng, MenuContext::Settings), aliasesFor(AppLang::Eng, MenuContext::Binding), aliasesFor(AppLang::Eng, MenuContext::Training)},
    {aliasesFor(AppLang::Zh, MenuContext::Settings), aliasesFor(AppLang::Zh, MenuContext::Binding), aliasesFor(AppLang::Zh, MenuContext::Training)},
};
inline constexpr unsigned count = 325;
inline constexpr SpritePlacement sprites[3][count] = {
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
        {0, 2, 2, 152, 48, 0, 76}, // 138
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
        {0, 156, 2, 160, 16, 0, 134}, // 161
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
        {0, 318, 2, 144, 16, 0, 131}, // 293
        {0, 464, 2, 522, 48, 0, 174}, // 294
        {0, 988, 2, 432, 48, 0, 144}, // 295
        {0, 1422, 2, 477, 48, 0, 159}, // 296
        {0, 2, 52, 354, 48, 0, 118}, // 297
        {0, 358, 52, 396, 48, 0, 132}, // 298
        {0, 756, 52, 384, 48, 0, 128}, // 299
        {0, 1142, 52, 588, 48, 0, 196}, // 300
        {0, 2, 102, 441, 48, 0, 147}, // 301
        {0, 445, 102, 417, 48, 0, 139}, // 302
        {0, 864, 102, 417, 48, 0, 139}, // 303
        {0, 1283, 102, 300, 48, 0, 100}, // 304
        {0, 1585, 102, 378, 48, 0, 126}, // 305
        {0, 2, 152, 339, 48, 0, 113}, // 306
        {0, 343, 152, 339, 48, 0, 113}, // 307
        {0, 684, 152, 300, 48, 0, 100}, // 308
        {0, 986, 152, 534, 48, 0, 178}, // 309
        {0, 1522, 152, 417, 48, 0, 139}, // 310
        {0, 2, 202, 360, 48, 0, 120}, // 311
        {0, 364, 202, 256, 16, 0, 188}, // 312
        {0, 622, 202, 417, 48, 0, 139}, // 313
        {0, 1041, 202, 417, 48, 0, 139}, // 314
        {0, 1460, 202, 378, 48, 0, 126}, // 315
        {0, 2, 252, 339, 48, 0, 113}, // 316
        {0, 343, 252, 339, 48, 0, 113}, // 317
        {0, 684, 252, 417, 48, 0, 139}, // 318
        {0, 1103, 252, 339, 48, 0, 113}, // 319
        {0, 1444, 252, 339, 48, 0, 113}, // 320
        {0, 2, 302, 378, 48, 0, 126}, // 321
        {0, 382, 302, 246, 48, 0, 82}, // 322
        {0, 630, 302, 378, 48, 0, 126}, // 323
        {0, 1010, 302, 378, 48, 0, 126}, // 324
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
        {0, 2, 2, 152, 48, 0, 76}, // 138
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
        {0, 156, 2, 160, 16, 0, 134}, // 161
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
        {0, 318, 2, 144, 16, 0, 131}, // 293
        {0, 464, 2, 240, 16, 0, 211}, // 294
        {0, 706, 2, 192, 16, 0, 160}, // 295
        {0, 900, 2, 208, 16, 0, 174}, // 296
        {0, 1110, 2, 160, 16, 0, 153}, // 297
        {0, 1272, 2, 160, 16, 0, 148}, // 298
        {0, 1434, 2, 208, 16, 0, 197}, // 299
        {0, 1644, 2, 345, 16, 0, 320}, // 300
        {0, 2, 52, 336, 16, 0, 243}, // 301
        {0, 340, 52, 368, 16, 0, 289}, // 302
        {0, 710, 52, 368, 16, 0, 287}, // 303
        {0, 1080, 52, 416, 16, 0, 292}, // 304
        {0, 1498, 52, 336, 16, 0, 240}, // 305
        {0, 2, 102, 352, 16, 0, 264}, // 306
        {0, 356, 102, 304, 16, 0, 219}, // 307
        {0, 662, 102, 336, 16, 0, 263}, // 308
        {0, 1000, 102, 334, 16, 0, 320}, // 309
        {0, 1336, 102, 320, 16, 0, 243}, // 310
        {0, 1658, 102, 272, 16, 0, 190}, // 311
        {0, 2, 152, 256, 16, 0, 188}, // 312
        {0, 260, 152, 368, 16, 0, 273}, // 313
        {0, 630, 152, 368, 16, 0, 276}, // 314
        {0, 1000, 152, 335, 16, 0, 320}, // 315
        {0, 1337, 152, 400, 16, 0, 307}, // 316
        {0, 2, 202, 385, 16, 0, 320}, // 317
        {0, 389, 202, 391, 16, 0, 320}, // 318
        {0, 782, 202, 324, 16, 0, 320}, // 319
        {0, 1108, 202, 352, 16, 0, 274}, // 320
        {0, 1462, 202, 352, 16, 0, 261}, // 321
        {0, 2, 252, 352, 16, 0, 243}, // 322
        {0, 356, 252, 346, 16, 0, 320}, // 323
        {0, 704, 252, 348, 16, 0, 320}, // 324
    },
    { // zh
        {0, 2, 2, 152, 48, 0, 76}, // 0
        {0, 156, 2, 80, 48, 0, 40}, // 1
        {0, 2, 2, 152, 48, 0, 76}, // 2
        {0, 156, 2, 80, 48, 0, 40}, // 3
        {0, 238, 2, 152, 48, 0, 76}, // 4
        {0, 392, 2, 152, 48, 0, 76}, // 5
        {0, 546, 2, 152, 48, 0, 76}, // 6
        {0, 700, 2, 152, 48, 0, 76}, // 7
        {0, 854, 2, 188, 48, 0, 94}, // 8
        {0, 1044, 2, 152, 48, 0, 76}, // 9
        {0, 1198, 2, 152, 48, 0, 76}, // 10
        {0, 1352, 2, 152, 48, 0, 76}, // 11
        {0, 1506, 2, 152, 48, 0, 76}, // 12
        {0, 1660, 2, 152, 48, 0, 76}, // 13
        {0, 854, 2, 188, 48, 0, 94}, // 14
        {0, 1044, 2, 152, 48, 0, 76}, // 15
        {0, 1352, 2, 152, 48, 0, 76}, // 16
        {0, 1814, 2, 152, 48, 0, 76}, // 17
        {0, 2, 52, 152, 48, 0, 76}, // 18
        {0, 156, 52, 152, 48, 0, 76}, // 19
        {0, 310, 52, 224, 48, 0, 112}, // 20
        {0, 536, 52, 152, 48, 0, 76}, // 21
        {0, 690, 52, 116, 48, 0, 58}, // 22
        {0, 808, 52, 188, 48, 0, 94}, // 23
        {0, 998, 52, 152, 48, 0, 76}, // 24
        {0, 1152, 52, 152, 48, 0, 76}, // 25
        {0, 1306, 52, 152, 48, 0, 76}, // 26
        {0, 1460, 52, 80, 48, 0, 40}, // 27
        {0, 1542, 52, 116, 48, 0, 58}, // 28
        {0, 1660, 52, 152, 48, 0, 76}, // 29
        {0, 1814, 52, 152, 48, 0, 76}, // 30
        {0, 2, 102, 152, 48, 0, 76}, // 31
        {0, 156, 102, 152, 48, 0, 76}, // 32
        {0, 310, 102, 152, 48, 0, 76}, // 33
        {0, 464, 102, 152, 48, 0, 76}, // 34
        {0, 618, 102, 152, 48, 0, 76}, // 35
        {0, 156, 2, 80, 48, 0, 40}, // 36
        {0, 772, 102, 116, 48, 0, 58}, // 37
        {0, 890, 102, 80, 48, 0, 40}, // 38
        {0, 972, 102, 80, 48, 0, 40}, // 39
        {0, 1054, 102, 80, 48, 0, 40}, // 40
        {0, 1136, 102, 80, 48, 0, 40}, // 41
        {0, 1218, 102, 80, 48, 0, 40}, // 42
        {0, 1300, 102, 80, 48, 0, 40}, // 43
        {0, 1382, 102, 152, 48, 0, 76}, // 44
        {0, 1536, 102, 80, 48, 0, 40}, // 45
        {0, 1618, 102, 44, 48, 0, 22}, // 46
        {0, 1664, 102, 44, 48, 0, 22}, // 47
        {0, 1710, 102, 80, 48, 0, 40}, // 48
        {0, 2, 152, 260, 48, 0, 130}, // 49
        {0, 264, 152, 260, 48, 0, 130}, // 50
        {0, 1044, 2, 152, 48, 0, 76}, // 51
        {0, 526, 152, 80, 48, 0, 40}, // 52
        {0, 608, 152, 152, 48, 0, 76}, // 53
        {0, 762, 152, 80, 48, 0, 40}, // 54
        {0, 844, 152, 188, 48, 0, 94}, // 55
        {0, 762, 152, 80, 48, 0, 40}, // 56
        {0, 1034, 152, 152, 48, 0, 76}, // 57
        {0, 1188, 152, 152, 48, 0, 76}, // 58
        {0, 1342, 152, 152, 48, 0, 76}, // 59
        {0, 1496, 152, 80, 48, 0, 40}, // 60
        {0, 1578, 152, 80, 48, 0, 40}, // 61
        {0, 1660, 152, 152, 48, 0, 76}, // 62
        {0, 1814, 152, 80, 48, 0, 40}, // 63
        {0, 2, 202, 152, 48, 0, 76}, // 64
        {0, 156, 202, 152, 48, 0, 76}, // 65
        {}, // 66
        {}, // 67
        {0, 310, 202, 152, 48, 0, 76}, // 68
        {0, 464, 202, 152, 48, 0, 76}, // 69
        {0, 618, 202, 116, 48, 0, 58}, // 70
        {0, 736, 202, 152, 48, 0, 76}, // 71
        {0, 890, 202, 80, 48, 0, 40}, // 72
        {0, 972, 202, 152, 48, 0, 76}, // 73
        {0, 1126, 202, 224, 48, 0, 112}, // 74
        {0, 2, 2, 152, 48, 0, 76}, // 75
        {0, 156, 2, 80, 48, 0, 40}, // 76
        {0, 1352, 202, 80, 48, 0, 40}, // 77
        {0, 1434, 202, 116, 48, 0, 58}, // 78
        {0, 1552, 202, 152, 48, 0, 76}, // 79
        {0, 310, 202, 152, 48, 0, 76}, // 80
        {0, 464, 202, 152, 48, 0, 76}, // 81
        {0, 1706, 202, 188, 48, 0, 94}, // 82
        {0, 2, 252, 152, 48, 0, 76}, // 83
        {0, 156, 252, 152, 48, 0, 76}, // 84
        {0, 310, 252, 224, 48, 0, 112}, // 85
        {0, 536, 252, 152, 48, 0, 76}, // 86
        {0, 690, 252, 188, 48, 0, 94}, // 87
        {0, 880, 252, 224, 48, 0, 112}, // 88
        {0, 1106, 252, 152, 48, 0, 76}, // 89
        {0, 1260, 252, 152, 48, 0, 76}, // 90
        {0, 2, 2, 152, 48, 0, 76}, // 91
        {0, 156, 2, 80, 48, 0, 40}, // 92
        {0, 1414, 252, 152, 48, 0, 76}, // 93
        {0, 1568, 252, 152, 48, 0, 76}, // 94
        {0, 1722, 252, 152, 48, 0, 76}, // 95
        {0, 1876, 252, 152, 48, 0, 76}, // 96
        {0, 2, 302, 152, 48, 0, 76}, // 97
        {0, 156, 302, 80, 48, 0, 40}, // 98
        {0, 238, 302, 152, 48, 0, 76}, // 99
        {0, 2, 2, 152, 48, 0, 76}, // 100
        {0, 156, 2, 80, 48, 0, 40}, // 101
        {0, 392, 302, 152, 48, 0, 76}, // 102
        {0, 546, 302, 152, 48, 0, 76}, // 103
        {0, 700, 302, 152, 48, 0, 76}, // 104
        {0, 854, 302, 224, 48, 0, 112}, // 105
        {0, 1080, 302, 224, 48, 0, 112}, // 106
        {0, 1306, 302, 224, 48, 0, 112}, // 107
        {0, 1532, 302, 224, 48, 0, 112}, // 108
        {0, 1434, 202, 116, 48, 0, 58}, // 109
        {0, 310, 202, 152, 48, 0, 76}, // 110
        {0, 464, 202, 152, 48, 0, 76}, // 111
        {0, 1552, 202, 152, 48, 0, 76}, // 112
        {0, 536, 252, 152, 48, 0, 76}, // 113
        {0, 690, 252, 188, 48, 0, 94}, // 114
        {0, 1758, 302, 224, 48, 0, 112}, // 115
        {0, 2, 352, 152, 48, 0, 76}, // 116
        {0, 156, 352, 152, 48, 0, 76}, // 117
        {0, 1352, 202, 80, 48, 0, 40}, // 118
        {0, 310, 352, 80, 48, 0, 40}, // 119
        {0, 392, 352, 152, 48, 0, 76}, // 120
        {0, 546, 352, 116, 48, 0, 58}, // 121
        {0, 664, 352, 152, 48, 0, 76}, // 122
        {0, 818, 352, 152, 48, 0, 76}, // 123
        {0, 972, 352, 152, 48, 0, 76}, // 124
        {0, 2, 2, 152, 48, 0, 76}, // 125
        {0, 156, 2, 80, 48, 0, 40}, // 126
        {0, 1126, 352, 152, 48, 0, 76}, // 127
        {0, 1280, 352, 152, 48, 0, 76}, // 128
        {0, 2, 2, 152, 48, 0, 76}, // 129
        {0, 156, 2, 80, 48, 0, 40}, // 130
        {0, 1434, 352, 152, 48, 0, 76}, // 131
        {0, 536, 252, 152, 48, 0, 76}, // 132
        {0, 1588, 352, 152, 48, 0, 76}, // 133
        {0, 690, 252, 188, 48, 0, 94}, // 134
        {0, 1742, 352, 44, 48, 0, 22}, // 135
        {0, 1788, 352, 44, 48, 0, 22}, // 136
        {0, 1834, 352, 80, 48, 0, 40}, // 137
        {0, 2, 402, 152, 48, 0, 76}, // 138
        {0, 156, 402, 116, 48, 0, 58}, // 139
        {0, 274, 402, 80, 48, 0, 40}, // 140
        {0, 356, 402, 206, 48, 0, 103}, // 141
        {0, 564, 402, 206, 48, 0, 103}, // 142
        {0, 772, 402, 206, 48, 0, 103}, // 143
        {0, 980, 402, 206, 48, 0, 103}, // 144
        {0, 1188, 402, 206, 48, 0, 103}, // 145
        {0, 1396, 402, 206, 48, 0, 103}, // 146
        {0, 1604, 402, 206, 48, 0, 103}, // 147
        {0, 1812, 402, 206, 48, 0, 103}, // 148
        {0, 2, 452, 126, 48, 0, 63}, // 149
        {0, 130, 452, 122, 48, 0, 61}, // 150
        {0, 254, 452, 124, 48, 0, 62}, // 151
        {0, 380, 452, 120, 48, 0, 60}, // 152
        {0, 502, 452, 122, 48, 0, 61}, // 153
        {0, 626, 452, 118, 48, 0, 59}, // 154
        {0, 746, 452, 100, 48, 0, 50}, // 155
        {0, 848, 452, 98, 48, 0, 49}, // 156
        {0, 948, 452, 100, 48, 0, 50}, // 157
        {0, 1050, 452, 96, 48, 0, 48}, // 158
        {0, 1148, 452, 96, 48, 0, 48}, // 159
        {0, 1246, 452, 94, 48, 0, 47}, // 160
        {0, 1342, 452, 188, 48, 0, 94}, // 161
        {0, 1532, 452, 134, 48, 0, 67}, // 162
        {0, 1668, 452, 134, 48, 0, 67}, // 163
        {0, 1804, 452, 134, 48, 0, 67}, // 164
        {0, 2, 502, 134, 48, 0, 67}, // 165
        {0, 138, 502, 134, 48, 0, 67}, // 166
        {0, 274, 502, 134, 48, 0, 67}, // 167
        {0, 410, 502, 44, 48, 0, 22}, // 168
        {0, 456, 502, 80, 48, 0, 40}, // 169
        {0, 538, 502, 44, 48, 0, 22}, // 170
        {0, 584, 502, 80, 48, 0, 40}, // 171
        {0, 666, 502, 80, 48, 0, 40}, // 172
        {0, 748, 502, 80, 48, 0, 40}, // 173
        {0, 830, 502, 44, 48, 0, 22}, // 174
        {0, 876, 502, 80, 48, 0, 40}, // 175
        {0, 958, 502, 104, 48, 0, 52}, // 176
        {0, 1064, 502, 118, 48, 0, 59}, // 177
        {0, 1184, 502, 134, 48, 0, 67}, // 178
        {0, 1320, 502, 80, 48, 0, 40}, // 179
        {0, 1402, 502, 142, 48, 0, 71}, // 180
        {0, 1546, 502, 148, 48, 0, 74}, // 181
        {0, 1696, 502, 144, 48, 0, 72}, // 182
        {0, 1842, 502, 136, 48, 0, 68}, // 183
        {0, 2, 552, 142, 48, 0, 71}, // 184
        {0, 146, 552, 148, 48, 0, 74}, // 185
        {0, 296, 552, 148, 48, 0, 74}, // 186
        {0, 446, 552, 148, 48, 0, 74}, // 187
        {0, 596, 552, 148, 48, 0, 74}, // 188
        {0, 746, 552, 148, 48, 0, 74}, // 189
        {0, 896, 552, 148, 48, 0, 74}, // 190
        {0, 1046, 552, 148, 48, 0, 74}, // 191
        {0, 1196, 552, 148, 48, 0, 74}, // 192
        {0, 1346, 552, 148, 48, 0, 74}, // 193
        {0, 1496, 552, 148, 48, 0, 74}, // 194
        {0, 1646, 552, 188, 48, 0, 94}, // 195
        {0, 1836, 552, 44, 48, 0, 22}, // 196
        {0, 1882, 552, 44, 48, 0, 22}, // 197
        {0, 1460, 52, 80, 48, 0, 40}, // 198
        {0, 2, 602, 152, 48, 0, 76}, // 199
        {0, 156, 602, 152, 48, 0, 76}, // 200
        {0, 310, 602, 152, 48, 0, 76}, // 201
        {0, 464, 602, 152, 48, 0, 76}, // 202
        {0, 618, 602, 44, 48, 0, 22}, // 203
        {0, 664, 602, 104, 48, 0, 52}, // 204
        {0, 770, 602, 118, 48, 0, 59}, // 205
        {0, 890, 602, 134, 48, 0, 67}, // 206
        {0, 1026, 602, 44, 48, 0, 22}, // 207
        {0, 1072, 602, 102, 48, 0, 51}, // 208
        {0, 1176, 602, 98, 48, 0, 49}, // 209
        {0, 1276, 602, 80, 48, 0, 40}, // 210
        {0, 1358, 602, 44, 48, 0, 22}, // 211
        {0, 1404, 602, 152, 48, 0, 76}, // 212
        {0, 1558, 602, 234, 48, 0, 117}, // 213
        {0, 1794, 602, 150, 48, 0, 75}, // 214
        {0, 2, 652, 150, 48, 0, 75}, // 215
        {0, 154, 652, 118, 48, 0, 59}, // 216
        {0, 274, 652, 80, 48, 0, 40}, // 217
        {0, 356, 652, 148, 48, 0, 74}, // 218
        {0, 506, 652, 148, 48, 0, 74}, // 219
        {0, 656, 652, 80, 48, 0, 40}, // 220
        {0, 738, 652, 152, 48, 0, 76}, // 221
        {0, 892, 652, 80, 48, 0, 40}, // 222
        {0, 974, 652, 80, 48, 0, 40}, // 223
        {0, 1056, 652, 116, 48, 0, 58}, // 224
        {0, 1174, 652, 152, 48, 0, 76}, // 225
        {0, 1328, 652, 150, 48, 0, 75}, // 226
        {0, 1480, 652, 150, 48, 0, 75}, // 227
        {0, 1632, 652, 154, 48, 0, 77}, // 228
        {0, 1788, 652, 80, 48, 0, 40}, // 229
        {0, 1870, 652, 116, 48, 0, 58}, // 230
        {0, 2, 702, 116, 48, 0, 58}, // 231
        {0, 120, 702, 152, 48, 0, 76}, // 232
        {0, 274, 702, 152, 48, 0, 76}, // 233
        {0, 428, 702, 224, 48, 0, 112}, // 234
        {0, 654, 702, 80, 48, 0, 40}, // 235
        {0, 392, 302, 152, 48, 0, 76}, // 236
        {0, 736, 702, 116, 48, 0, 58}, // 237
        {0, 854, 702, 152, 48, 0, 76}, // 238
        {0, 1008, 702, 80, 48, 0, 40}, // 239
        {0, 1090, 702, 80, 48, 0, 40}, // 240
        {0, 1172, 702, 80, 48, 0, 40}, // 241
        {0, 1254, 702, 152, 48, 0, 76}, // 242
        {0, 854, 302, 224, 48, 0, 112}, // 243
        {0, 700, 302, 152, 48, 0, 76}, // 244
        {0, 1408, 702, 152, 48, 0, 76}, // 245
        {0, 1562, 702, 80, 48, 0, 40}, // 246
        {0, 1644, 702, 116, 48, 0, 58}, // 247
        {0, 1762, 702, 188, 48, 0, 94}, // 248
        {0, 1952, 702, 80, 48, 0, 40}, // 249
        {0, 2, 752, 116, 48, 0, 58}, // 250
        {0, 120, 752, 152, 48, 0, 76}, // 251
        {0, 274, 752, 188, 48, 0, 94}, // 252
        {0, 464, 752, 80, 48, 0, 40}, // 253
        {0, 546, 752, 116, 48, 0, 58}, // 254
        {0, 1136, 102, 80, 48, 0, 40}, // 255
        {0, 1836, 552, 44, 48, 0, 22}, // 256
        {0, 1882, 552, 44, 48, 0, 22}, // 257
        {0, 664, 752, 80, 48, 0, 40}, // 258
        {0, 746, 752, 188, 48, 0, 94}, // 259
        {0, 936, 752, 188, 48, 0, 94}, // 260
        {0, 1126, 752, 224, 48, 0, 112}, // 261
        {0, 1352, 752, 224, 48, 0, 112}, // 262
        {0, 1578, 752, 260, 48, 0, 130}, // 263
        {0, 1840, 752, 152, 48, 0, 76}, // 264
        {0, 2, 802, 224, 48, 0, 112}, // 265
        {0, 228, 802, 224, 48, 0, 112}, // 266
        {0, 454, 802, 198, 48, 0, 99}, // 267
        {0, 654, 802, 198, 48, 0, 99}, // 268
        {0, 854, 802, 198, 48, 0, 99}, // 269
        {0, 1054, 802, 220, 48, 0, 110}, // 270
        {0, 1276, 802, 152, 48, 0, 76}, // 271
        {0, 1430, 802, 150, 48, 0, 75}, // 272
        {0, 1582, 802, 150, 48, 0, 75}, // 273
        {0, 1734, 802, 154, 48, 0, 77}, // 274
        {0, 1890, 802, 152, 48, 0, 76}, // 275
        {0, 2, 852, 142, 48, 0, 71}, // 276
        {0, 146, 852, 142, 48, 0, 71}, // 277
        {0, 290, 852, 142, 48, 0, 71}, // 278
        {0, 434, 852, 142, 48, 0, 71}, // 279
        {0, 578, 852, 142, 48, 0, 71}, // 280
        {0, 722, 852, 142, 48, 0, 71}, // 281
        {0, 866, 852, 142, 48, 0, 71}, // 282
        {0, 1010, 852, 142, 48, 0, 71}, // 283
        {0, 1154, 852, 142, 48, 0, 71}, // 284
        {0, 1298, 852, 142, 48, 0, 71}, // 285
        {0, 1442, 852, 80, 48, 0, 40}, // 286
        {0, 1524, 852, 188, 48, 0, 94}, // 287
        {0, 1714, 852, 188, 48, 0, 94}, // 288
        {0, 1532, 302, 224, 48, 0, 112}, // 289
        {0, 2, 902, 152, 48, 0, 76}, // 290
        {0, 156, 902, 152, 48, 0, 76}, // 291
        {0, 310, 902, 224, 48, 0, 112}, // 292
        {0, 1152, 52, 152, 48, 0, 76}, // 293
        {0, 536, 902, 152, 48, 0, 76}, // 294
        {0, 690, 902, 286, 48, 0, 143}, // 295
        {0, 978, 902, 304, 48, 0, 152}, // 296
        {0, 1284, 902, 276, 48, 0, 138}, // 297
        {0, 1562, 902, 252, 48, 0, 126}, // 298
        {0, 1816, 902, 116, 48, 0, 58}, // 299
        {0, 2, 952, 342, 48, 0, 171}, // 300
        {0, 346, 952, 296, 48, 0, 148}, // 301
        {0, 644, 952, 328, 48, 0, 164}, // 302
        {0, 974, 952, 292, 48, 0, 146}, // 303
        {0, 1268, 952, 256, 48, 0, 128}, // 304
        {0, 1526, 952, 292, 48, 0, 146}, // 305
        {0, 1820, 952, 220, 48, 0, 110}, // 306
        {0, 2, 1002, 292, 48, 0, 146}, // 307
        {0, 296, 1002, 292, 48, 0, 146}, // 308
        {0, 590, 1002, 328, 48, 0, 164}, // 309
        {0, 920, 1002, 256, 48, 0, 128}, // 310
        {0, 1178, 1002, 206, 48, 0, 103}, // 311
        {0, 1386, 1002, 224, 48, 0, 112}, // 312
        {0, 1612, 1002, 256, 48, 0, 128}, // 313
        {0, 2, 1052, 256, 48, 0, 128}, // 314
        {0, 260, 1052, 256, 48, 0, 128}, // 315
        {0, 518, 1052, 292, 48, 0, 146}, // 316
        {0, 812, 1052, 256, 48, 0, 128}, // 317
        {0, 1070, 1052, 292, 48, 0, 146}, // 318
        {0, 1364, 1052, 256, 48, 0, 128}, // 319
        {0, 1622, 1052, 256, 48, 0, 128}, // 320
        {0, 2, 1102, 256, 48, 0, 128}, // 321
        {0, 260, 1102, 188, 48, 0, 94}, // 322
        {0, 450, 1102, 292, 48, 0, 146}, // 323
        {0, 744, 1102, 292, 48, 0, 146}, // 324
    },
};
inline constexpr uint16_t x_0_161[] = {0, 14, 28, 41, 55, 68, 80, 92, 105, 118};
inline constexpr uint16_t x_0_293[] = {0, 11, 24, 38, 51, 73, 87, 101, 115};
inline constexpr uint16_t x_0_312[] = {0, 11, 23, 31, 38, 49, 66, 74, 93, 101, 111, 133, 144, 154, 161, 172};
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
inline constexpr auto glyphRuns = [] {
    std::array<std::array<GlyphRun, count>, 3> runs{};
    runs[0][161] = {x_0_161, std::size(x_0_161)};
    runs[0][293] = {x_0_293, std::size(x_0_293)};
    runs[0][312] = {x_0_312, std::size(x_0_312)};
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
} // namespace i18n::base_ui
