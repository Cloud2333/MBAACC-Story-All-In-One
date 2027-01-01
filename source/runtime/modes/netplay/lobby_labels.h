#pragma once
#include "session_flow.h"
#include "native_art.h"

// Screen 25 only. The existing menu owns cursor movement, sounds and
// Information lifetime. The lobby and result pages draw their own stock-art
// list and Information. The code editor supplements the original entry list.
// MENU_CUSTOM_ONLINE (id 379 in trilang_menu_spec.json) is the only atlas
// token here. SNx rows use the specialSprite callback before SPx.
// MENU_CUSTOM_LOBBY and MENU_CUSTOM_RESULT are private.
namespace custom_online::ui {
// --- Localized status & feedback tables ---
using Lang = i18n::AppLang;
inline constexpr char entryPage[] = "MENU_CUSTOM_ONLINE";
inline constexpr char roomPage[] = "MENU_CUSTOM_LOBBY";
inline constexpr char resultPage[] = "MENU_CUSTOM_RESULT";
struct Words {
    const wchar_t* lines[std::size(i18n::locales)];
    const wchar_t* operator[](Lang lang) const noexcept {
        return lines[unsigned(lang) < std::size(lines) ? unsigned(lang) : 1];
    }
};
inline constexpr Words title{
    {L"CUSTOM ONLINE", L"CUSTOM ONLINE", L"自定义联机", L"사용자 대전", L"СВОЯ ИГРА ПО СЕТИ",
     L"SALON PERSONNALISÉ", L"SALA PERSONALIZADA"}};
inline constexpr Words notice{{L"独立したロビーです。NETWORK MODE・ランク戦とは別です。",
                               L"Standalone lobby. Separate from Network Mode and Ranked.",
                               L"独立联机房间，与原版网络对战及排位赛分开。",
                               L"기존 네트워크 모드 및 랭크전과 분리된 로비입니다.",
                               L"Отдельное лобби вне сетевого режима и рейтинга.",
                               L"Salon indépendant du jeu en ligne classique et des matchs classés.",
                               L"Sala independiente del modo en línea y de las partidas clasificatorias."}};
inline constexpr Words feedback[] = {
    {{L"", L"", L"", L"", L"", L"", L""}},
    {{L"ルーム作成中...", L"Creating room...", L"正在创建房间...", L"방 생성 중...",
      L"Создание комнаты...", L"Création du salon...", L"Creando sala..."}},
    {{L"入室中...", L"Joining room...", L"正在加入房间...", L"입장 중...", L"Вход в комнату...",
      L"Connexion au salon...", L"Entrando en la sala..."}},
    {{L"ルームコードを確認してください。", L"Check the room code.", L"请检查房间码。",
      L"방 코드를 확인하세요.", L"Проверьте код комнаты.",
      L"Vérifiez le code du salon.", L"Comprueba el código de la sala."}},
    {{L"クリップボード使用中。再試行してください。", L"Clipboard busy. Try again.",
      L"剪贴板正忙，请重试。", L"클립보드 사용 중. 다시 시도하세요.",
      L"Буфер обмена занят. Повторите попытку.",
      L"Presse-papiers occupé. Réessayez.", L"Portapapeles ocupado. Inténtalo de nuevo."}},
    {{L"操作に失敗しました。", L"Request failed. Please try again.", L"操作失败，请重试。",
      L"실패했습니다. 다시 시도하세요.", L"Ошибка. Повторите попытку.",
      L"Échec de l'opération. Réessayez.", L"Falló la operación. Inténtalo de nuevo."}},
    {{L"空きがありません。", L"No free seat in this mode.", L"该模式下没有空位。",
      L"이 모드에는 빈자리가 없습니다.", L"В этом режиме нет свободных мест.",
      L"Aucune place libre dans ce mode.", L"No hay sitios libres en este modo."}},
    {{L"選べる空き席がありません。", L"Seat unavailable.", L"该席位不可用。",
      L"선택할 수 없는 자리입니다.", L"Место недоступно.", L"Place indisponible.", L"Sitio no disponible."}},
    {{L"ホストのみ変更できます。", L"Only the host can change this.", L"仅房主可更改。",
      L"방장만 변경할 수 있습니다.", L"Изменить может только хозяин.",
      L"Seul l'hôte peut modifier ce réglage.", L"Solo el anfitrión puede cambiar este ajuste."}},
    {{L"設定変更。再度準備してください。", L"Settings changed. Ready up again.",
      L"设置已更改，请重新准备。", L"설정 변경. 다시 준비하세요.",
      L"Настройки изменены. Подтвердите готовность.",
      L"Réglages modifiés. Confirmez à nouveau.", L"Ajustes modificados. Vuelve a confirmar."}},
    {{L"プレイヤーが入室しました。", L"A player joined.", L"有玩家加入房间。",
      L"플레이어가 입장했습니다.", L"Игрок вошёл в комнату.",
      L"Un joueur a rejoint le salon.", L"Un jugador entró en la sala."}},
    {{L"プレイヤーが退室しました。", L"A player left the room.", L"有玩家离开房间。",
      L"플레이어가 나갔습니다.", L"Игрок покинул комнату.",
      L"Un joueur a quitté le salon.", L"Un jugador salió de la sala."}},
    {{L"ホストが退室しました。", L"The host left the room.", L"房主已离开，房间已关闭。",
      L"방장이 나갔습니다.", L"Хозяин покинул комнату.",
      L"L'hôte a quitté le salon.", L"El anfitrión salió de la sala."}},
    {{L"バージョン不一致", L"Version mismatch", L"版本不一致", L"버전 불일치",
      L"Версии не совпадают", L"Versions incompatibles", L"Versiones incompatibles"}},
    {{L"チームAを待っています...", L"Waiting for Team A...", L"等待 A 队加入...", L"A팀 대기 중...",
      L"Ожидание команды A...", L"En attente de l'équipe A...", L"Esperando al equipo A..."}},
    {{L"チームBを待っています...", L"Waiting for Team B...", L"等待 B 队加入...", L"B팀 대기 중...",
      L"Ожидание команды B...", L"En attente de l'équipe B...", L"Esperando al equipo B..."}},
    {{L"4人またはCPU補充が必要です。", L"Fill both teams or enable CPU.",
      L"请凑齐四人或开启 CPU 补位。", L"4명을 모으거나 CPU를 켜세요.", L"Нужно 4 игрока или CPU.",
      L"Il faut 4 joueurs ou le CPU.", L"Hacen falta 4 jugadores o CPU."}},
    {{L"準備を待っています...", L"Waiting for players...", L"等待玩家准备...", L"준비 대기 중...",
      L"Ожидание готовности...", L"En attente des joueurs...", L"Esperando a los jugadores..."}},
    {{L"全員準備完了", L"All ready", L"全员已准备", L"모두 준비 완료", L"Все готовы",
      L"Tout le monde est prêt", L"Todos listos"}},
    {{L"招待画面を開き、コードをコピーしました。", L"Invite opened. Room code copied.",
      L"已打开邀请界面并复制房间码。", L"초대 창을 열고 방 코드를 복사했습니다.",
      L"Окно приглашений открыто. Код скопирован.",
      L"Fenêtre d'invitation ouverte. Code copié.", L"Ventana de invitaciones abierta. Código copiado."}},
    {{L"招待画面を開きました。コピー失敗。", L"Invite opened. Copy failed.",
      L"已打开邀请界面，复制失败。", L"초대 창을 열었습니다. 복사 실패.",
      L"Приглашения открыты. Ошибка копирования.", L"Fenêtre d'invitation ouverte. Échec de la copie.",
      L"Ventana de invitaciones abierta. Falló la copia."}},
    {{L"コードをコピーしました。招待画面は利用不可。", L"Code copied. Steam invites unavailable.",
      L"已复制房间码，暂时无法打开邀请界面。", L"코드 복사 완료. 초대 창을 열 수 없습니다.",
      L"Код скопирован. Приглашения недоступны.", L"Code copié. Invitations Steam indisponibles.",
      L"Código copiado. No se puede invitar por Steam."}},
    {{L"招待画面を開きました。", L"Invite opened.", L"已打开邀请界面。", L"초대 창을 열었습니다.",
      L"Окно приглашений открыто.",
      L"Fenêtre d'invitation ouverte.", L"Ventana de invitaciones abierta."}},
    {{L"コードを貼り付けました。", L"Room code pasted.", L"已粘贴房间码。",
      L"방 코드를 붙여넣었습니다.", L"Код вставлен.", L"Code du salon collé.", L"Código de sala pegado."}},
    {{L"キャラクター選択を同期中...", L"Syncing character select...", L"正在同步角色选择...",
      L"캐릭터 선택 동기화 중...", L"Синхронизация выбора бойцов...",
      L"Synchro des personnages...", L"Sincronizando la selección..."}},
    {{L"対戦準備中...", L"Launching match...", L"正在开始对战...", L"대전 시작 중...",
      L"Начало боя...", L"Lancement du combat...", L"Iniciando combate..."}},
    {{L"通信待機中...", L"WAITING FOR PEER...", L"等待对方响应...", L"상대 응답 대기 중...",
      L"ОЖИДАНИЕ ИГРОКА...", L"EN ATTENTE DE L'ADVERSAIRE...", L"ESPERANDO AL RIVAL..."}},
    {{L"接続が切れました", L"CONNECTION LOST", L"连接已断开", L"연결 끊김", L"СВЯЗЬ ПОТЕРЯНА",
      L"CONNEXION PERDUE", L"CONEXIÓN PERDIDA"}},
    {{L"同期ずれを検出", L"DESYNC DETECTED", L"检测到不同步", L"동기화 오류", L"РАССИНХРОНИЗАЦИЯ",
      L"DÉSYNCHRONISATION", L"DESINCRONIZACIÓN"}},
    {{L"他のプレイヤーの選択を待っています。", L"Waiting for other votes...",
      L"等待其他玩家选择...", L"다른 플레이어 선택 대기 중...", L"Ожидание выбора игроков...",
      L"En attente des autres votes...", L"Esperando los demás votos..."}},
    {{L"ルームに戻りました。", L"Returned to room.", L"已返回房间。", L"방으로 돌아왔습니다.",
      L"Возврат в комнату.", L"Retour au salon.", L"De vuelta en la sala."}},
    {{L"退室中...", L"Leaving room...", L"正在离开房间...", L"퇴장 중...",
      L"Выход из комнаты...", L"Sortie du salon...", L"Saliendo de la sala..."}},
    {{L"通信経路を確認中...", L"Negotiating connection...", L"正在协商联机线路...",
      L"연결 방식 확인 중...", L"Согласование подключения...",
      L"Négociation de la connexion...", L"Negociando la conexión..."}},
    {{L"P2P接続を確立中...", L"Establishing direct P2P...", L"正在建立 P2P 直连...",
      L"P2P 직접 연결 중...", L"Подключение по P2P...",
      L"Connexion P2P directe...", L"Conectando por P2P directo..."}},
    {{L"P2P接続不可。自動かSteamを選んでください。", L"Direct P2P unreachable. Switch to Auto or Steam.",
      L"P2P 直连未打通，请改选智能优先或仅 Steam。", L"P2P 연결 실패. 자동 또는 Steam을 선택하세요.",
      L"Нет связи по P2P. Выберите авто или Steam.",
      L"Échec P2P. Essayez Auto/Steam.", L"Sin P2P. Elige Auto o Steam."}},
    {{L"P2P専用とSteam専用は併用できません。", L"Pure P2P and Steam Only are incompatible.",
      L"传输模式冲突（纯净 P2P 与仅 Steam 不兼容）。", L"P2P 전용과 Steam 전용은 호환되지 않습니다.",
      L"Режимы «Только P2P» и «Только Steam» несовместимы.",
      L"Conflit : P2P seul / Steam seul.", L"Conflicto: Solo P2P / Solo Steam."}}};
static_assert(std::size(feedback) == unsigned(Status::Count));
inline const wchar_t* message(Status s, Lang lang) noexcept {
    return feedback[s < Status::Count ? unsigned(s) : 0][lang];
}

// --- Menu row definitions & option labels ---
struct Row {
    Words name, hint;
};
inline constexpr Words transportNames[] = {
    {{L"AUTO", L"AUTO", L"智能优先", L"자동", L"АВТО", L"AUTO", L"AUTO"}},
    {{L"PURE P2P", L"PURE P2P", L"纯净 P2P", L"P2P 전용", L"ТОЛЬКО P2P", L"P2P SEUL", L"SOLO P2P"}},
    {{L"STEAM ONLY", L"STEAM ONLY", L"仅 Steam", L"Steam 전용", L"ТОЛЬКО STEAM",
      L"STEAM SEUL", L"SOLO STEAM"}}};
inline constexpr Words transportHints[] = {
    {{L"直接接続を優先し、失敗時はSteamに切り替えます。",
      L"Try direct P2P first. Fall back to Steam if needed.",
      L"优先尝试 P2P 直连，无法直连时自动切换到 Steam。",
      L"P2P 직접 연결이 안 되면 Steam으로 전환합니다.",
      L"Сначала P2P. Если нет связи, игра перейдёт на Steam.",
      L"Connexion P2P directe ou, en cas d'échec, via Steam.",
      L"Conexión P2P directa. Si falla, se usa Steam."}},
    {{L"対戦には全員とのP2P直接接続が必要です。", L"All peers need direct P2P to play.",
      L"必须与全部玩家打通 P2P 直连才能开始对战。", L"모든 참가자와 직접 연결해야 대전할 수 있습니다.",
      L"Для боя нужна прямая связь со всеми игроками.",
      L"Chaque joueur doit être connecté en P2P à tous les autres.",
      L"Todos deben conectarse entre sí por P2P directo."}},
    {{L"独自のUDP接続を使わず、IPアドレスを共有しません。",
      L"Disable custom UDP and IP address exchange.", L"关闭自定义 UDP 直连和 IP 地址交换。",
      L"별도 UDP 연결과 IP 주소 교환을 끕니다.", L"Без прямого UDP и обмена IP-адресами в моде.",
      L"Désactive la liaison UDP directe et l'échange d'adresses IP.",
      L"Desactiva la conexión UDP directa y el intercambio de direcciones IP."}}};
inline constexpr Words matchHudHints[] = {
    {{L"対戦中は通信異常の警告のみ表示します。",
      L"Only connection warnings are shown during a match.",
      L"对战中隐藏底部延迟栏，仅在通信异常时显示警告。",
      L"대전 중 지연 표시를 숨기고 연결 경고만 표시합니다.",
      L"В бою показываются только предупреждения о связи.",
      L"Seules les alertes de connexion s'affichent en combat.",
      L"Solo se muestran avisos de conexión durante el combate."}},
    {{L"対戦画面下部に同期方式・応答・遅延を表示します。",
      L"Show sync mode, ping and delay at the bottom of the match screen.",
      L"在对战画面底部魔术回路之间显示同步模式、延迟与输入帧数。",
      L"대전 화면 하단에 동기화 방식, 핑, 입력 지연을 표시합니다.",
      L"Показывает режим синхронизации, пинг и задержку внизу экрана.",
      L"Affiche synchro, ping et délai en bas de l'écran de combat.",
      L"Muestra sincronía, ping y retardo en la parte inferior del combate."}}};
inline constexpr Row entry[] = {
    {{{L"CONNECTION", L"CONNECTION", L"传输方式", L"연결 방식", L"ПОДКЛЮЧЕНИЕ", L"CONNEXION", L"CONEXIÓN"}},
     {{L"左右または決定で接続方式を変更します。", L"Press left, right or confirm to switch connection.",
       L"按左右或确定键切换传输方式。", L"좌우 또는 결정 버튼으로 연결 방식을 변경합니다.",
       L"Смените режим стрелками или кнопкой подтверждения.",
       L"Changez de connexion avec gauche, droite ou la touche de validation.",
       L"Cambia de conexión con izquierda, derecha o el botón de confirmar."}}},
    {{{L"LATENCY HUD", L"LATENCY HUD", L"延迟显示", L"지연 표시", L"ПИНГ В БОЮ", L"INFOS RÉSEAU", L"DATOS DE RED"}},
     {{L"左右または決定で対戦中の遅延表示を切り替えます。",
       L"Press left, right or confirm to toggle the match latency HUD.",
       L"按左右或确定键开启或关闭对战中的延迟显示。",
       L"좌우 또는 결정 버튼으로 대전 중 지연 표시를 켜거나 끕니다.",
       L"Стрелками или кнопкой подтверждения включите или скройте пинг в бою.",
       L"Gauche, droite ou validation pour afficher les infos réseau en combat.",
       L"Izquierda, derecha o confirmar para activar o ocultar los datos de red."}}},
    {{{L"CREATE ROOM", L"CREATE ROOM", L"创建房间", L"방 만들기", L"СОЗДАТЬ КОМНАТУ",
       L"CRÉER UN SALON", L"CREAR SALA"}},
     {{L"Steamのフレンド用ルームを作成します。", L"Create a friends-only Steam room.",
       L"创建仅限 Steam 好友加入的房间。", L"Steam 친구 전용 방을 만듭니다.",
       L"Создать комнату для друзей в Steam.", L"Créez un salon réservé à vos amis Steam.",
       L"Crea una sala solo para tus amigos de Steam."}}},
    {{{L"JOIN BY ROOM CODE", L"JOIN BY ROOM CODE", L"输入房间码加入", L"코드로 참가", L"ВОЙТИ ПО КОДУ",
       L"REJOINDRE PAR CODE", L"ENTRAR CON CÓDIGO"}},
     {{L"ルームコードで参加します。", L"Enter or paste a room code.", L"输入或粘贴房间码加入。",
       L"방 코드를 입력하거나 붙여넣습니다.", L"Введите или вставьте код комнаты.",
       L"Saisissez ou collez le code du salon.", L"Escribe o pega el código de la sala."}}},
    {{{L"RETURN", L"RETURN", L"返回", L"돌아가기", L"НАЗАД", L"RETOUR", L"VOLVER"}},
     {{L"前のメニューに戻ります。", L"Return to the previous menu.", L"返回上一级菜单。",
       L"이전 메뉴로 돌아갑니다.", L"Вернуться в предыдущее меню.",
       L"Revenez au menu précédent.", L"Vuelve al menú anterior."}}}};
inline constexpr Row lobby[] = {
    {{{L"MODE", L"MODE", L"对战模式", L"대전 모드", L"РЕЖИМ", L"MODE", L"MODO"}},
     {{L"ホストが1対1・タッグ・チーム・ボス討伐を選びます。",
       L"Host selects 1v1, Tag, Team or 2v1 Boss Raid.",
       L"房主可选择单挑、搭档、团队或 2V1 讨伐模式。",
       L"방장이 1대1, 태그, 팀, 보스 토벌 중 선택합니다.",
       L"Хозяин выбирает дуэль, парный, командный бой или рейд.",
       L"L'hôte choisit duel, relais, équipe ou raid boss 2v1.",
       L"El anfitrión elige duelo, relevos, equipos o asalto 2v1."}}},
    {{{L"MY SEAT", L"MY SEAT", L"我的席位", L"내 자리", L"МОЁ МЕСТО", L"MA PLACE", L"MI SITIO"}},
     {{L"左右で空き席または観戦に移動します。", L"Use left or right to switch seat or spectate.",
       L"按左右键切换至空闲席位或观战席。", L"좌우로 빈자리 또는 관전으로 이동합니다.",
       L"Влево или вправо — выбрать место или стать зрителем.",
       L"Gauche/droite pour changer de place ou passer spectateur.",
       L"Izquierda/derecha para cambiar de sitio o pasar a espectador."}}},
    {{{L"EMPTY SEATS", L"EMPTY SEATS", L"空位补充", L"빈자리", L"ПУСТЫЕ МЕСТА", L"PLACES LIBRES", L"SITIOS LIBRES"}},
     {{L"2対2やボス討伐の空き席をCPUで補います。", L"Let the CPU fill empty seats in 2v2 / Boss Raid.",
       L"在 2V2 或 2V1 讨伐中由 CPU 补齐空位。",
       L"2대2 및 보스 토벌에서 빈자리를 CPU로 채웁니다.",
       L"В боях 2 на 2 и рейде CPU займёт свободные места.",
       L"En 2v2 ou raid boss, le CPU occupe les places libres.",
       L"En 2v2 o asalto, la CPU ocupa los sitios libres."}}},
    {{{L"HIDDEN BOSS / E-MOON", L"HIDDEN BOSS / E-MOON", L"隐藏首领 / 蚀月",
       L"숨겨진 보스 / 이클립스", L"БОССЫ / ЗАТМЕНИЕ", L"BOSS / ÉCLIPSE", L"JEFES / ECLIPSE"}},
     {{L"隠しボスとイクリプススタイルを解禁します。", L"Allow hidden bosses and Eclipse Style.",
       L"允许选择隐藏首领和蚀月模式。", L"숨겨진 보스와 이클립스 스타일을 허용합니다.",
       L"Разрешить скрытых боссов и Стиль Затмения.",
       L"Autorise les boss cachés et le style Éclipse.",
       L"Permite elegir jefes ocultos y el estilo Eclipse."}}},
    {{{L"EXTENDED STAGES", L"EXTENDED STAGES", L"扩展场地", L"추가 스테이지", L"ДОП. АРЕНЫ",
       L"ARÈNES BONUS", L"ESCENARIOS EXTRA"}},
     {{L"追加ステージを選択可能にします。", L"Include additional stages in stage select.",
       L"在场地选择中加入扩展场地。", L"추가 스테이지를 선택할 수 있습니다.",
       L"Добавить арены на экран выбора.",
       L"Ajoute des arènes à l'écran de sélection.", L"Añade escenarios a la selección."}}},
    {{{L"SPECIAL INTROS", L"SPECIAL INTROS", L"特殊开场", L"특수 연출", L"ОСОБЫЕ ВСТУПЛЕНИЯ",
       L"INTROS SPÉCIALES", L"INTROS ESPECIALES"}},
     {{L"対戦前の特殊演出を有効にします。", L"Enable special pre-battle introductions.",
       L"启用对战前的特殊开场演出。", L"대전 전 특수 연출을 켭니다.",
       L"Включить особые сцены перед боем.", L"Active les introductions spéciales avant le combat.",
       L"Activa las presentaciones especiales antes del combate."}}},
    {{{L"SYNC MODE", L"SYNC MODE", L"同步模式", L"동기화 방식", L"СИНХРОНИЗАЦИЯ", L"SYNCHRO", L"SINCRONÍA"}},
     {{L"ロールバックまたは遅延方式を選びます。",
       L"Choose rollback or delay-based synchronization.", L"可选择回滚或延迟同步。",
       L"롤백 또는 지연 방식을 선택합니다.", L"Выберите откат или задержку.",
       L"Choisissez la synchronisation par rollback ou par délai.",
       L"Elige la sincronización por rollback o por retardo."}}},
    {{{L"DELAY", L"DELAY", L"输入延迟", L"입력 지연", L"ЗАДЕРЖКА", L"DÉLAI DE SAISIE", L"RETARDO"}},
     {{L"入力遅延を自動または0～4フレームに設定します。", L"Set input delay to Auto or 0-4 frames.",
       L"设定输入延迟，可选自动或 0 至 4 帧。", L"입력 지연을 자동 또는 0~4프레임으로 설정합니다.",
       L"Задержка ввода выбирается автоматически или от 0 до 4 кадров.",
       L"Réglez le délai de saisie sur Auto ou de 0 à 4 images.",
       L"Ajusta el retardo de entrada a Auto o de 0 a 4 fotogramas."}}},
    {{{L"MODE OPTION", L"MODE OPTION", L"模式设置", L"모드 설정", L"НАСТРОЙКА",
       L"OPTION DU MODE", L"OPCIÓN DE MODO"}},
     {{L"1対1では追加のローカル設定はありません。", L"No extra local option in 1v1.",
       L"1V1 模式下无额外本地设置。", L"1대1에서는 추가 로컬 설정이 없습니다.",
       L"Для дуэли 1 на 1 нет доп. локальных настроек.",
       L"Aucune option locale supplémentaire en 1v1.",
       L"No hay opciones locales extra en 1v1."}}},
    {{{L"INVITE FRIEND", L"INVITE FRIEND", L"邀请好友", L"친구 초대", L"ПРИГЛАСИТЬ ДРУГА",
       L"INVITER UN AMI", L"INVITAR A UN AMIGO"}},
     {{L"Steamで招待し、ルームコードをコピーします。",
       L"Open Steam invites and copy the room code.", L"打开 Steam 好友邀请界面并复制房间码。",
       L"Steam 초대 창을 열고 방 코드를 복사합니다.",
       L"Открыть приглашения Steam и скопировать код.",
       L"Ouvre la fenêtre d'invitation Steam et copie le code du salon.",
       L"Abre la ventana de invitaciones de Steam y copia el código de la sala."}}},
    {{{L"READY", L"READY", L"准备", L"준비", L"ГОТОВ", L"PRÊT", L"LISTO"}},
     {{L"現在の設定で対戦準備を完了します。", L"Confirm you are ready with these rules.",
       L"确认当前规则并准备对战。", L"현재 규칙으로 대전을 준비합니다.",
       L"Подтвердить готовность к бою по этим правилам.",
       L"Confirmez que vous êtes prêt à jouer avec ces règles.",
       L"Confirma que estás listo para jugar con estas reglas."}}},
    {{{L"LEAVE ROOM", L"LEAVE ROOM", L"离开房间", L"방 나가기", L"ПОКИНУТЬ КОМНАТУ",
       L"QUITTER LE SALON", L"SALIR DE LA SALA"}},
     {{L"ルームを退出してメニューに戻ります。", L"Leave this room and return to the menu.",
       L"离开当前房间并返回菜单。", L"방을 나가 메뉴로 돌아갑니다.",
       L"Покинуть комнату и вернуться в меню.",
       L"Quittez le salon pour revenir au menu.", L"Sal de la sala y vuelve al menú."}}}};
inline constexpr Row raidBossRow = {
    {{L"TARGET BOSS", L"TARGET BOSS", L"目标首领", L"토벌 보스", L"ЦЕЛЬ РЕЙДА", L"BOSS CIBLE",
      L"JEFE OBJETIVO"}},
    {{L"挑戦する巨大ボス（HP2倍）を選びます。", L"Choose the Giant Boss (2x HP).",
      L"选择要讨伐的巨型首领（双倍血量）。", L"토벌할 거대 보스(HP 2배)를 선택합니다.",
      L"Выберите гигантского босса (2x HP).", L"Choisissez le boss géant (PV x2).",
      L"Elige el jefe gigante (2x PV)."}}};
inline constexpr Row tagKeyRow = {
    {{L"TAG BUTTON", L"TAG BUTTON", L"换人按键", L"교대 버튼", L"СМЕНА БОЙЦА", L"TOUCHE RELAIS",
      L"BOTÓN RELEVO"}},
    {{L"左右で自分のタッグ交代ボタンを変更します（個人設定）。",
      L"Left/right to change your Tag swap button (local setting).",
      L"按左右键修改个人换人按键，不影响他人准备。",
      L"좌우로 개인 태그 교대 버튼을 변경합니다.",
      L"Влево/вправо — сменить свою кнопку смены (локально).",
      L"Gauche/droite : touche de relais (réglage local).",
      L"Izq./der.: cambia tu botón de relevo (ajuste local)."}}};
inline constexpr Row teamOutlineRow = {
    {{L"TEAM OUTLINE", L"TEAM OUTLINE", L"队伍轮廓", L"팀 외곽선", L"КОНТУР КОМАНДЫ",
      L"CONTOUR ÉQUIPE", L"CONTORNO EQUIPO"}},
    {{L"左右でチーム戦の輪郭表示を変更します（個人設定）。",
      L"Left/right to set Team outline display (local setting).",
      L"按左右键切换个人队伍轮廓显示，不影响他人准备。",
      L"좌우로 팀전 외곽선 표시를 변경합니다(개인 설정).",
      L"Влево/вправо — настроить контур команды (локально).",
      L"Gauche/droite : contour d'équipe (réglage local).",
      L"Izq./der.: contorno de equipo (ajuste local)."}}};
inline constexpr Row spectatingRow = {
    {{L"SPECTATING", L"SPECTATING", L"观战等待中", L"관전 대기 중", L"ОЖИДАНИЕ БОЯ",
      L"EN SPECTATEUR", L"ESPECTANDO"}},
    {{L"対戦開始後に自動で観戦画面へ入ります。",
      L"You will watch automatically when the match starts.",
      L"对局开始后将自动进入观战，期间按取消可随时返回。",
      L"대전이 시작되면 자동으로 관전 화면으로 들어갑니다.",
      L"Вы автоматически начнёте просмотр, когда бой стартует.",
      L"Vous regarderez automatiquement au début du combat.",
      L"Verás el combate automáticamente al empezar."}}};
inline constexpr Row unready = {
    {{L"CANCEL READY", L"CANCEL READY", L"取消准备", L"준비 취소", L"НЕ ГОТОВ",
      L"ANNULER MA CONFIRMATION", L"CANCELAR CONFIRMACIÓN"}},
    {{L"準備完了を取り消します。", L"Withdraw your ready status.", L"取消准备状态。",
      L"준비를 취소합니다.", L"Отменить готовность.",
      L"Indiquez que vous n'êtes plus prêt.", L"Indica que ya no estás listo."}}};
inline constexpr Row start = {
    {{L"START MATCH", L"START MATCH", L"开始对战", L"대전 시작", L"НАЧАТЬ БОЙ",
      L"LANCER LE COMBAT", L"INICIAR COMBATE"}},
    {{L"全員でキャラクター選択に進みます。", L"Start character select for everyone.",
      L"全员进入角色选择。", L"모두 캐릭터 선택으로 이동합니다.",
      L"Перейти к выбору бойцов для всех игроков.",
      L"Tous les joueurs passent au choix du personnage.",
      L"Todos los jugadores pasan a elegir personaje."}}};
inline constexpr Row results[] = {
    {{{L"REMATCH", L"REMATCH", L"再战", L"재대전", L"РЕВАНШ", L"REVANCHE", L"REVANCHA"}},
     {{L"全員の同意で同じキャラクターで再戦します。",
       L"Rematch with the same fighters if everyone agrees.", L"全员同意后使用原角色再战。",
       L"모두 동의하면 같은 캐릭터로 재대전합니다.",
       L"Повторить бой теми же бойцами, если все согласны.",
       L"Si tous acceptent, rejouez avec les mêmes personnages.",
       L"Si todos aceptan, vuelve a luchar con los mismos personajes."}}},
    {{{L"CHANGE CHARACTERS", L"CHANGE CHARACTERS", L"更换角色", L"캐릭터 변경", L"СМЕНИТЬ БОЙЦОВ",
       L"CHANGER DE PERSONNAGE", L"CAMBIAR DE PERSONAJE"}},
     {{L"全員でキャラクターを選び直します。", L"Return everyone to character select.",
       L"全员重新选择角色。", L"모두 캐릭터를 다시 선택합니다.", L"Вернуться к выбору бойцов.",
       L"Tous les joueurs choisissent à nouveau leur personnage.",
       L"Todos los jugadores vuelven a elegir personaje."}}},
    {{{L"RETURN TO LOBBY", L"RETURN TO LOBBY", L"返回房间", L"로비로 돌아가기", L"ВЕРНУТЬСЯ В ЛОББИ",
       L"RETOUR AU SALON", L"VOLVER A LA SALA"}},
     {{L"ロビーで設定や席を変更します。", L"Choose seats or change rules in the lobby.",
       L"回到房间调整席位或规则。", L"로비에서 자리나 규칙을 변경합니다.",
       L"Сменить места или правила в лобби.", L"Changez de place ou de règles dans le salon.",
       L"Cambia de sitio o modifica las reglas en la sala."}}}};

inline constexpr Words modes[] = {
    {{L"1V1 CUSTOM", L"1V1 CUSTOM", L"自定义 1V1", L"1대1 사용자 대전", L"ДУЭЛЬ 1 НА 1",
      L"DUEL 1V1", L"DUELO 1V1"}},
    {{L"TAG 2V2", L"TAG 2V2", L"搭档对战 2V2", L"태그 배틀 2대2", L"ПАРНЫЙ 2 НА 2",
      L"EN RELAIS", L"POR RELEVOS"}},
    {{L"TEAM 2V2", L"TEAM 2V2", L"团队对战 2V2", L"팀 배틀 2대2", L"КОМАНДНЫЙ 2 НА 2",
      L"EN ÉQUIPE", L"POR EQUIPOS"}},
    {{L"BOSS RAID 2V1", L"BOSS RAID 2V1", L"团队 2V1 讨伐", L"보스 토벌 2대1", L"РЕЙД 2 НА 1",
      L"RAID BOSS 2V1", L"ASALTO JEFE 2V1"}}};
inline constexpr Words raidBossNames[] = {
    {{L"G秋葉", L"G-AKIHA", L"巨型秋叶", L"G 아키하", L"G-АКИХА", L"G-AKIHA", L"G-AKIHA"}},
    {{L"黒G666", L"BLACK G666", L"黑G666", L"블랙 G666", L"ЧЁРНЫЙ G666", L"G666 NOIR",
      L"G666 NEGRO"}},
    {{L"オシリスの砂", L"OSIRIS", L"奥西里斯之砂", L"오시리스의 모래", L"ПРАХ ОСИРИСА", L"OSIRIS",
      L"OSIRIS"}},
    {{L"RANDOM", L"RANDOM", L"随机", L"랜덤", L"СЛУЧАЙНО", L"ALÉATOIRE", L"AL AZAR"}}};
inline constexpr Words raidBossHeader{{L"GIANT BOSS  2x HP", L"GIANT BOSS  2x HP", L"巨型首领  HP 2×",
                                       L"거대 보스  HP 2×", L"БОСС  HP 2×", L"BOSS GÉANT  PV ×2",
                                       L"JEFE GIGANTE  PV ×2"}};
inline constexpr Words spectateLabel{{L"SPECTATE", L"SPECTATE", L"观战", L"관전", L"ЗРИТЕЛЬ",
                                      L"SPECTATEUR", L"ESPECTADOR"}};
inline constexpr Words spectatorsHeading{{L"SPECTATORS", L"SPECTATORS", L"观战席", L"관전석",
                                          L"ЗРИТЕЛИ", L"SPECTATEURS", L"ESPECTADORES"}};
inline constexpr Words spectatingStatus{{L"対戦を観戦中...", L"Match in progress...",
                                         L"对局进行中（观战）...", L"대전 진행 중...",
                                         L"Идёт бой...", L"Combat en cours...",
                                         L"Combate en curso..."}};
inline constexpr Words spectatorHudBadge{{L"観戦中  |  キャンセルで退出",
                                          L"SPECTATE  |  CANCEL TO LEAVE",
                                          L"观战中  |  按取消返回房间",
                                          L"관전 중  |  취소로 나가기",
                                          L"ЗРИТЕЛЬ  |  ОТМЕНА — ВЫЙТИ",
                                          L"SPECTATEUR  |  ANNULER POUR QUITTER",
                                          L"ESPECTADOR  |  CANCELAR PARA SALIR"}};
inline constexpr Words teams[] = {{{L"TEAM A", L"TEAM A", L"A 队", L"A팀", L"КОМАНДА A",
                                    L"ÉQUIPE A", L"EQUIPO A"}},
                                  {{L"TEAM B", L"TEAM B", L"B 队", L"B팀", L"КОМАНДА B",
                                    L"ÉQUIPE B", L"EQUIPO B"}}};
inline constexpr Words on{{L"ON", L"ON", L"开", L"켜기", L"ВКЛ", L"Oui", L"Sí"}};
inline constexpr Words off{{L"OFF", L"OFF", L"关", L"끄기", L"ВЫКЛ", L"Non", L"No"}};
inline constexpr Words rollbackLabel{{L"ROLLBACK", L"ROLLBACK", L"回滚", L"롤백", L"ОТКАТ",
                                      L"ROLLBACK", L"ROLLBACK"}};
inline constexpr Words delayLabel{{L"DELAY", L"DELAY", L"延迟", L"지연", L"ЗАДЕРЖКА", L"DÉLAI", L"RETARDO"}};
inline constexpr Words automatic{{L"AUTO", L"AUTO", L"自动", L"자동", L"АВТО", L"Auto", L"Auto"}};
inline constexpr Words unfilled{{L"[OPEN]", L"[OPEN]", L"[空位]", L"[빈자리]", L"[СВОБОДНО]",
                                 L"[LIBRE]", L"[LIBRE]"}};
inline constexpr Words codeLabel{{L"CODE", L"CODE", L"房间码", L"방 코드", L"КОД", L"CODE", L"CÓDIGO"}};
inline constexpr Words joinLabel{{L"JOIN", L"JOIN", L"加入", L"참가", L"ВОЙТИ", L"REJOINDRE", L"ENTRAR"}};
inline constexpr Words eraseLabel{{L"DELETE", L"DELETE", L"删除", L"삭제", L"СТЕРЕТЬ",
                                   L"EFFACER", L"BORRAR"}};
inline constexpr Words inputHint{
    {L"入力・Ctrl+Vで貼り付け、Enterで参加。", L"Type or paste with Ctrl+V. Press Enter to join.",
     L"键入房间码或按 Ctrl+V 粘贴，按回车加入。", L"입력 또는 Ctrl+V로 붙여넣기. Enter로 참가.",
     L"Введите код или вставьте его (Ctrl+V). Enter для входа.",
     L"Tapez le code ou collez-le avec Ctrl+V. Validez avec Enter.",
     L"Escribe el código o pégalo con Ctrl+V. Pulsa Enter para entrar."}};
inline constexpr Words pickerHint{{L"上下で選択、左右で移動、決定で入力。",
                                   L"Up/down to select, left/right to move, confirm to enter.",
                                   L"上下选字符，左右移动光标，按确定输入。",
                                   L"상하로 선택, 좌우로 이동, 결정으로 입력.",
                                   L"Вверх/вниз для выбора, влево/вправо для перемещения.",
                                   L"Haut/bas : choix. Gauche/droite : curseur. Validez pour saisir.",
                                   L"Arriba/abajo: elegir. Izquierda/derecha: mover. Confirma para escribir."}};
inline constexpr Words editorKeys{{L"Ctrl+V  貼り付け", L"Ctrl+V  PASTE", L"Ctrl+V  粘贴",
                                   L"Ctrl+V  붙여넣기", L"Ctrl+V  ВСТАВИТЬ",
                                   L"Ctrl+V  COLLER", L"Ctrl+V  PEGAR"}};
inline constexpr Words optionHint{
    {L"ホストが設定を変更すると準備が解除されます。", L"Host rule changes reset guest readiness.",
     L"房主修改规则后，其他玩家须重新准备。", L"방장이 규칙을 바꾸면 참가자의 준비가 해제됩니다.",
     L"При смене правил гостям нужно подтвердить готовность.",
     L"Si l'hôte change les règles, les invités doivent confirmer à nouveau.",
     L"Si el anfitrión cambia las reglas, los invitados deben volver a confirmar."}};

// --- View snapshots & row metadata ---
// A copied view remains valid through a native measure/draw cycle. No game
// object is retained. Rebuild after a locale switch and after every update.
struct View {
    Phase phase;
    Status notice;
    Id local;
    Room room;
    Code code;
    unsigned row, cursor, pick;
    Format format;
    Lang lang;
    uint64_t time;
    TransportPolicy transport;
    bool matchHud;
    uint8_t voteMask; // Guests receive participation only, never another player's choice.
};
struct Match {
    Lang lang;
    Status fault;
    unsigned pingMs, delay, frames;
    bool always;
    SyncMode syncMode;
    unsigned depth;
    bool spectator;
};
static_assert(std::is_trivial_v<View> && std::is_standard_layout_v<View> &&
              std::is_trivial_v<Match>);
inline View view(const Session& s, unsigned row, Lang lang = i18n::currentLang()) noexcept {
    return {s.phase,         s.notice,      s.local,  s.room,      s.editor.code, row,
            s.editor.cursor, s.editor.pick, s.format, lang,        s.now,         s.transport,
            s.matchHud,      0};
}
template <class Snapshot>
inline View drawView(const Session& s, unsigned row, const Snapshot& snapshot) noexcept {
    auto v = view(s, row);
    if (v.phase == Phase::PostMatchMenu && !s.owner() && snapshot.phase == uint8_t(v.phase) &&
        snapshot.revision == v.room.revision && snapshot.serial == v.room.serial) {
        v.voteMask = snapshot.voteMask;
    }
    return v;
}
inline bool roomPageActive(Phase p) noexcept {
    return p == Phase::InLobby || p == Phase::PostMatchMenu || p == Phase::SyncingCss ||
           p == Phase::LaunchingMatch || p == Phase::InMatch;
}
inline bool nativePage(Phase p) noexcept {
    return roomPageActive(p) || p == Phase::JoinCodeInput;
}
inline const wchar_t* modeName(Mode m, Lang lang) noexcept {
    return modes[unsigned(m) < std::size(modes) ? unsigned(m) : 0u][lang];
}
inline const wchar_t* transportName(TransportPolicy p, Lang lang) noexcept {
    return transportNames[unsigned(p) < std::size(transportNames) ? unsigned(p) : 0u][lang];
}
inline const wchar_t* transportHint(TransportPolicy p, Lang lang) noexcept {
    return transportHints[unsigned(p) < std::size(transportHints) ? unsigned(p) : 0u][lang];
}
inline bool voted(const View& v, unsigned seat) noexcept {
    if (seat >= 4) {
        return false;
    }
    const auto& p = v.room.seats[seat];
    return p.id && (p.vote != Choice::None || (v.voteMask & (1u << seat)));
}
inline const char* page(Phase p) noexcept {
    if (p >= Phase::EntryMenu && p <= Phase::JoiningLobby) {
        return entryPage;
    }
    if (p == Phase::InLobby || p == Phase::SyncingCss || p == Phase::InMatch) {
        return roomPage;
    }
    if (p == Phase::PostMatchMenu || p == Phase::LaunchingMatch) {
        return resultPage;
    }
    return nullptr;
}
inline unsigned count(Phase p) noexcept {
    const char* const pg = page(p);
    return pg == roomPage ? 12 : pg == entryPage ? 5 : pg ? 3 : 0;
}
inline bool editable(const View& v, unsigned i) noexcept {
    const char* const pg = page(v.phase);
    if (pg == entryPage) {
        return i < 2;
    }
    if (pg != roomPage) {
        return false;
    }
    if (i == 1) {
        return true;
    }
    if (i == 8) {
        return v.room.rules.mode != Mode::Duel;
    }
    if (v.local != v.room.host) {
        return false;
    }
    if (i == 2 && v.room.rules.mode == Mode::Duel) {
        return false;
    }
    if (i == 5 && (v.room.rules.mode == Mode::Team || v.room.rules.mode == Mode::BossRaid)) {
        return false;
    }
    return i < 8;
}
inline const Row& selected(const View& v, unsigned i) noexcept {
    const char* const pg = page(v.phase);
    if (pg == roomPage) {
        if (i == 3 && v.room.rules.mode == Mode::BossRaid) {
            return raidBossRow;
        }
        if (i == 8) {
            const auto mode = v.room.rules.mode;
            return mode == Mode::Tag                                ? tagKeyRow
                   : (mode == Mode::Team || mode == Mode::BossRaid) ? teamOutlineRow
                                                                    : lobby[8];
        }
        if (i == 10) {
            const int seat = findSeat(v.room, v.local);
            if (v.local == v.room.host && validation(v.room) == Status::AllReady) {
                return start;
            }
            if (seat < 0) {
                return spectatingRow;
            }
            if (v.room.seats[seat].ready) {
                return unready;
            }
        }
        return lobby[i < 12 ? i : 0];
    }
    if (pg == resultPage) {
        if (v.local != v.room.host && isSpectator(v.room, v.local) && i == 2) {
            return lobby[11]; // Guest spectator can leave cleanly from PostMatchMenu.
        }
        return results[i < 3 ? i : 0];
    }
    return entry[i < 5 ? i : 0];
}
namespace text_fmt {
inline size_t appendView(wchar_t* dst, size_t cap, size_t pos, std::wstring_view s) noexcept {
    const size_t n = pos < cap ? (std::min)(s.size(), cap - pos) : size_t{0};
    if (n) {
        std::memcpy(dst + pos, s.data(), n * sizeof(wchar_t));
        pos += n;
    }
    return pos;
}
inline size_t appendUint(wchar_t* dst, size_t cap, size_t pos, unsigned v) noexcept {
    wchar_t rev[12];
    size_t digits = 0;
    do {
        rev[digits++] = wchar_t(L'0' + (v % 10u));
        v /= 10u;
    } while (v);
    while (digits && pos < cap) {
        dst[pos++] = rev[--digits];
    }
    return pos;
}
template <size_t N>
inline std::wstring_view ratio(wchar_t (&buf)[N], unsigned a, unsigned b) noexcept {
    size_t n = appendUint(buf, N, 0, a);
    n = appendView(buf, N, n, L" / ");
    n = appendUint(buf, N, n, b);
    return {buf, n};
}
template <size_t N>
inline std::wstring_view uintSuffix(wchar_t (&buf)[N], unsigned v,
                                    std::wstring_view suffix) noexcept {
    size_t n = appendUint(buf, N, 0, v);
    n = appendView(buf, N, n, suffix);
    return {buf, n};
}
template <size_t N>
inline std::wstring_view join(wchar_t (&buf)[N], std::wstring_view a, std::wstring_view b,
                              std::wstring_view c = {}) noexcept {
    size_t n = appendView(buf, N, 0, a);
    n = appendView(buf, N, n, b);
    n = appendView(buf, N, n, c);
    return {buf, n};
}
} // namespace text_fmt
inline std::wstring_view valueView(const View& v, unsigned i, wchar_t* buf, size_t cap) noexcept {
    if (page(v.phase) == entryPage) {
        if (i == 0) {
            return transportName(v.transport, v.lang);
        }
        if (i == 1) {
            return (v.matchHud ? on : off)[v.lang];
        }
        return {};
    }
    const auto& r = v.room.rules;
    const auto l = v.lang;
    switch (i) {
    case 0:
        return modeName(r.mode, l);
    case 1: {
        const int seat = findSeat(v.room, v.local);
        if (seat < 0) {
            return isSpectator(v.room, v.local) ? spectateLabel[l] : L"-";
        }
        size_t n = text_fmt::appendView(buf, cap, 0, teams[seat / 2][l]);
        n = text_fmt::appendView(buf, cap, n, seat & 1 ? L" - 2P" : L" - 1P");
        return {buf, n};
    }
    case 2:
        return r.cpu ? L"CPU" : off[l];
    case 3:
        return r.mode == Mode::BossRaid ? raidBossNames[r.bossChoice < 4 ? r.bossChoice : 0][l]
                                        : (r.bossMoon ? on : off)[l];
    case 4:
        return (r.stages ? on : off)[l];
    case 5:
        return (r.intros ? on : off)[l];
    case 6:
        return (r.syncMode == SyncMode::Rollback ? rollbackLabel : delayLabel)[l];
    case 7: {
        if (!r.delay) {
            return automatic[l];
        }
        size_t n = text_fmt::appendUint(buf, cap, 0, unsigned(r.delay - 1));
        n = text_fmt::appendView(buf, cap, n, L"F");
        return {buf, n};
    }
    case 8:
        return L"—";
    default:
        return {};
    }
}
template <size_t N>
inline std::wstring_view valueView(const View& v, unsigned i, wchar_t (&buf)[N]) noexcept {
    return valueView(v, i, buf, N);
}
inline std::wstring value(const View& v, unsigned i) {
    wchar_t buf[64];
    return std::wstring(valueView(v, i, buf));
}
struct Information {
    const wchar_t *first, *second;
};
inline Information info(const View& v) noexcept {
    const auto l = v.lang;
    const bool edit = v.phase == Phase::JoinCodeInput;
    Information lines{edit ? inputHint[l] : selected(v, v.row).hint[l],
                      edit ? pickerHint[l] : notice[l]};
    if (v.notice != Status::None) {
        lines.second = message(v.notice, l);
    } else if (v.phase == Phase::EntryMenu) {
        if (!v.row) {
            lines.second = transportHint(v.transport, l);
        } else if (v.row == 1) {
            lines.second = matchHudHints[v.matchHud ? 1 : 0][l];
        }
    } else if (v.phase == Phase::InLobby) {
        if (v.row < 8 && v.row != 1) {
            lines.second = v.local == v.room.host ? optionHint[l] : message(Status::HostOnly, l);
        } else if (v.row == 10) {
            lines.second = message(validation(v.room), l);
        }
    } else if (v.phase == Phase::PostMatchMenu) {
        lines.second = message(Status::PostVote, l);
    }
    return lines;
}
inline bool bindInfo(void* nativeInfo, const View& v) noexcept {
    if (!page(v.phase) || v.lang != i18n::currentLang()) {
        return false;
    }
    const auto lines = info(v);
    return expui::skin::bindInfo(nativeInfo, lines.first, lines.second, v.lang, i18n::assign);
}

// --- Native menu label resolution & page construction ---
inline constexpr char const* entryKeys[] = {"\035SNE0", "\035SNE1", "\035SNE2", "\035SNE3",
                                            "\035SNE4"};
inline constexpr char const* lobbyKeys[] = {"\035SNL0", "\035SNL1", "\035SNL2", "\035SNL3",
                                            "\035SNL4", "\035SNL5", "\035SNL6", "\035SNL7",
                                            "\035SNL8", "\035SNL9", "\035SNLA", "\035SNLB"};
inline constexpr char const* valueKeys[] = {"\035SNV0", "\035SNV1", "\035SNV2", "\035SNV3",
                                            "\035SNV4", "\035SNV5", "\035SNV6", "\035SNV7",
                                            "\035SNV8"};
inline constexpr char const* resultKeys[] = {"\035SNR0", "\035SNR1", "\035SNR2"};
inline constexpr int left = 64, center = 284, nameWidth = 140, valueWidth = 136,
                     actionWidth = 288;
inline constexpr int entryNameWidth = 144, entryValueWidth = 152, transportOffset = 236;
// OptionValueRow (0x529198) centers its choice value at left + offset (align = 1).
static_assert(left + entryNameWidth + 16 <= left + transportOffset - entryValueWidth / 2);
static_assert(left + transportOffset + entryValueWidth / 2 <= 384 - 8);
static_assert(left + nameWidth + 12 <= center - valueWidth / 2);
static_assert(center + valueWidth / 2 <= 384 - 16);
inline constexpr int step(unsigned i) noexcept {
    return i == 2 || i == 8 || i == 10 ? 28 : 22;
}
inline constexpr int entryStep(unsigned i) noexcept {
    return i == 1 || i == 3 ? 30 : 24;
}
inline std::wstring_view labelView(const View& v, unsigned i, bool isValue,
                                   wchar_t (&buf)[80]) noexcept {
    if (!isValue) {
        return selected(v, i).name[v.lang];
    }
    if (!editable(v, i)) {
        return valueView(v, i, buf);
    }
    wchar_t valBuf[64];
    return text_fmt::join(buf, L"< ", valueView(v, i, valBuf), L" >");
}
inline std::wstring label(const View& v, unsigned i, bool isValue) {
    wchar_t buf[80];
    return std::wstring(labelView(v, i, isValue, buf));
}
inline int widthLimit(Phase p, unsigned i, bool isValue) noexcept {
    const char* const pg = page(p);
    if (pg == entryPage && i < 2) {
        return isValue ? entryValueWidth : entryNameWidth;
    }
    return isValue ? valueWidth : (pg == roomPage && i < 9 ? nameWidth : actionWidth);
}
// Native 16x16 row, 3x raster. Fit the complete run by changing its design
// advance only. Never trim the source or mutate the shared glyph cache.
struct Labels {
    i18n::SpritePlacement positions[23]{};
    std::optional<i18n::LabelResult> resolve(const View& v, const i18n::LocaleSnapshot& snap,
                                             const char* key) noexcept {
        if (!key || strncmp(key, "\035SN", 3)) {
            return {};
        }
        const bool entryVal = key[3] == 'T';
        const bool val = entryVal || key[3] == 'V';
        const char* const pg = page(v.phase);
        const char group = pg == roomPage ? 'L' : pg == resultPage ? 'R' : pg == entryPage ? 'E' : 0;
        const i18n::LabelResult blank{i18n::LabelKind::NativeBytes, ""};
        if (!group || !key[3] ||
            (entryVal ? group != 'E' || (key[4] != '0' && key[4] != '1')
                      : val ? group != 'L' : group != key[3]) ||
            (key[4] != 'A' && key[4] != 'B' && (key[4] < '0' || key[4] > '9')) || key[5]) {
            return blank;
        }
        const unsigned i = key[4] == 'A' ? 10u : key[4] == 'B' ? 11u : unsigned(key[4] - '0');
        if (i >= (val ? 9u : count(v.phase)) || v.lang != snap.lang ||
            v.lang != i18n::currentLang() || expui::detail::frame.epoch != snap.deviceEpoch) {
            return blank;
        }
        try {
            wchar_t buf[80];
            if (auto* g = expui::detail::lookupCell(labelView(v, i, val, buf), 2048, 40, 48)) {
                auto& pos = positions[entryVal ? 21 + i : (val ? 12 : 0) + i];
                pos = g->placement;
                pos.advance = (std::min)(pos.advance, widthLimit(v.phase, i, val));
                return i18n::LabelResult{i18n::LabelKind::SpritePlacement, nullptr, &pos,
                                         &g->handle};
            }
        } catch (...) {
            i18n::report("Custom online row unavailable");
        }
        return blank;
    }
};
// Use the caller's native factories (the same ones used by MENU_TAG).
// Construct each page once. Suppress native A/B and horizontal routing
// on these pages in moveMenu. Pass the original vertical movement through.
template <class Builder>
inline bool appendPages(Builder& b, void* pages, void* root, BYTE* parent, const char* titleToken) {
    if (!pages || !root || !parent || !titleToken) {
        return false;
    }
    auto* first = b.submenu(root, parent, entryPage);
    if (!first) {
        return false;
    }
    b.push(pages, first);
    auto* room = b.submenu(root, first, roomPage);
    if (!room) {
        return false;
    }
    b.push(pages, room);
    auto* result = b.submenu(root, room, resultPage);
    if (!result) {
        return false;
    }
    b.push(pages, result);
    const auto add = [&](BYTE* pg, void* raw, unsigned i) {
        if (!raw) {
            return false;
        }
        i18n::field<int>(raw, 0x18) = pg == first ? entryStep(i) : step(i);
        b.push(pg + 0x40, raw);
        return true;
    };
    static constexpr char const* entryValKeys[] = {"\035SNT0", "\035SNT1"};
    for (unsigned i = 0; i < 2; ++i) {
        auto* opt = b.option(entryKeys[i], entryPage, 0, transportOffset);
        if (!add(first, opt, i)) {
            return false;
        }
        b.choice(opt, entryValKeys[i], "VALUE", 0);
    }
    for (unsigned i = 0; i < 3; ++i) {
        if (!add(first, b.link(entryKeys[i + 2], entryPage), i + 2) ||
            !add(result, b.link(resultKeys[i], resultPage), i)) {
            return false;
        }
    }
    for (unsigned i = 0; i < 12; ++i) {
        if (i < 9) {
            auto* opt = b.option(lobbyKeys[i], roomPage, 0, center - left);
            if (!add(room, opt, i)) {
                return false;
            }
            b.choice(opt, valueKeys[i], "VALUE", 0);
        } else if (!add(room, b.link(lobbyKeys[i], roomPage), i)) {
            return false;
        }
    }
    auto* link = b.link(titleToken, entryPage);
    if (!link) {
        return false;
    }
    b.push(parent + 0x40, link);
    return true;
}

} // namespace custom_online::ui
