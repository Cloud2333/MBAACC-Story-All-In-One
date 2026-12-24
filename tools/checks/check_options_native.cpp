// x86 offline contract test. Treat MBAA.exe strictly as data. Dispatch only
// the real proxy hooks, with C++ doubles for the original EXE's functions.
#define MBAACC_TEST_HOST
#include "../../source/runtime/hook.cpp"
#include <thread>
#include <sstream>
#include <iostream>
#pragma comment(lib, "d3d9.lib")
using namespace i18n;
#define VERIFY(x) do { if (!(x)) { fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x); std::abort(); } } while(false)

namespace fixture {
BYTE page[0xE0]{}, row[0x64]{}, settings[0x1EC]{}, values[2][0x34]{};
void* items[3]{values[0],values[1]};
int saved, updates, loads, recalc, requested, lastSlot, textures, releases;
bool exitNow, displayOnly, doDefault;
std::string hint[3];
fs::path ini;
HANDLE resetReady, resetDone;
DWORD startupId;
void* __cdecl alloc(size_t n) { return calloc(1,n); }
void* __fastcall construct(void* p, void*, const char* token, const char* key, int index) {
    VERIFY(menuTokenId(token)==138 && !strcmp(key,"SIMPLIFIED_CHINESE") && index==2);
    field<int>(p,0x30)=index;
    return p;
}
void __fastcall append(void* r, void*, void* value) {
    VERIFY(r==row && rowCount(row,2));
    items[2]=value;
    field<void**>(row,0x5C)=items+3;
}
void __fastcall pushRow(void* v, void*, void** p) { VERIFY(v==page && *p==row); }
void __fastcall select(void* ctrl, void*, const char* key, int slot) {
    VERIFY(ctrl==page && !strcmp(key,"SELECT_LANGUAGE") && slot>=0 && slot<=2);
    field<int>(row,0x50)=slot;
}
void __fastcall defaults(void* s,void*) { field<int>(s,0x17C)=1; }
void __cdecl save() {
    lastSlot=field<int>(settings,0x17C);
    VERIFY(lastSlot==active()->nativeSlot && lastSlot!=2);
    ++saved;
}
void* __fastcall copy(void* p, void*, const char* s, size_t n) {
    if (n<16) memcpy(p,s,n+1);
    else {
        field<char*>(p,0)=_strdup(s);
        VERIFY(field<char*>(p,0));
    }
    field<size_t>(p,0x10)=n;
    field<size_t>(p,0x14)=std::max<size_t>(15,n);
    return p;
}
void* __fastcall makeInfo(void* p,void*) { return p; }
void __fastcall destruct(void* p,void*) {
    auto begin=field<BYTE*>(p,0xB0);
    for (auto s=begin; s!=field<BYTE*>(p,0xB4); s+=0x18)
        if (field<unsigned>(s,0x14)>=16) free(field<void*>(s,0));
    free(begin);
}
std::string data(const char* path) {
    auto s=current();
    auto route=hostRoute(s,path,Operation::PackCheck);
    VERIFY(route.action==Action::Override && route.file && route.file->lang==locales[int(s->lang)]);
    FileHandle h{hookedCreateFileA(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr)};
    VERIFY(h.value!=INVALID_HANDLE_VALUE);
    DWORD n=GetFileSize(h.value,nullptr), got=0;
    std::string bytes(n,0);
    VERIFY(ReadFile(h.value,bytes.data(),n,&got,nullptr) && got==n);
    return bytes;
}
void __fastcall load(void* p,void*,const char* path) {
    VERIFY(strstr(path,current()->lang==AppLang::Eng ? "\\eng\\" : "\\jpn\\"));
    std::istringstream in(data(path));
    auto r=static_cast<BYTE*>(alloc(0x30*64));
    field<BYTE*>(p,0xB0)=r;
    bool info=false;
    for (std::string line; std::getline(in,line);) {
        if (line.find("[Information]")==0) info=true;
        if (!info || line.empty()) continue;
        auto pos=line.find('=');
        if (pos==std::string::npos) continue;
        auto k=line.substr(0,line.find_last_not_of(" \t",pos-1)+1);
        auto v=line.substr(line.find_first_not_of(" \t",pos+1));
        VERIFY(r-field<BYTE*>(p,0xB0)<0x30*64);
        copy(r,nullptr,k.c_str(),k.size());
        copy(r+0x18,nullptr,v.c_str(),v.size());
        r+=0x30;
    }
    field<BYTE*>(p,0xB4)=r;
    ++loads;
}
void __fastcall updateInfoFixture(void* p,void*) {
    VERIFY(preparingLocale && field<void*>(page,0xD8)==p && current()!=active());
    VERIFY(field<float>(p,0x100)==1 && field<int>(p,0)==1);
    VERIFY(!strcmp(stringData(static_cast<BYTE*>(p)+0x20),"SELECT_LANGUAGE"));
    for (auto r=field<BYTE*>(p,0xB0); r!=field<BYTE*>(p,0xB4); r+=0x30)
        if (!strcmp(stringData(r),"SELECT_LANGUAGE")) hint[int(current()->lang)]=stringData(r+0x18);
    VERIFY(!hint[int(current()->lang)].empty());
}
void* __fastcall bitmap(const char* name) {
    const auto bytes=data(name);
    return memcpy(alloc(bytes.size()),bytes.data(),bytes.size());
}
void* __fastcall texture(const char* name) {
    VERIFY(!memcmp(data((std::string(name)+".dds").c_str()).data(),"DDS ",4));
    ++textures;
    return alloc(4);
}
void __fastcall release(void* p,void*) { free(p); ++releases; }
void __fastcall recalculate(int slot) {
    VERIFY(slot==0 && field<int>(settings,0x17C)==current()->nativeSlot);
    ++recalc;
}
// Supply real registers and the original exit EBP-4 local for the naked hooks.
// Their jump continuations return to this fixture, never to mapped host bytes.
__declspec(naked) void resume() { __asm ret }
__declspec(naked) void bootSlot() {
    __asm {
        push edi
        lea edi, settings
        call selectNativeSlot
        pop edi
        ret
    }
}
__declspec(naked) void writes(int) {
    __asm {
        push ebp
        mov ebp, esp
        push ebx
        push esi
        push edi
        lea ebx, row
        lea esi, settings
        mov edi, esi
        mov eax, [ebx+50h]
        mov eax, [items+eax*4]
        mov eax, [eax+30h]
        cmp dword ptr [ebp+8], 0
        jne leavePage
        call writeLanguageUpdate
        jmp done
    leavePage:
        push ebp
        mov ebp, esp
        push ebx
        call writeLanguageExit
        add esp, 4
        pop ebp
    done:
        pop edi
        pop esi
        pop ebx
        pop ebp
        ret
    }
}
void __cdecl update() {
    ++updates;
    field<int>(row,0x50)=requested;
    writes(0);
    if (doDefault) {
        defaultLanguage(settings,nullptr);
        initLanguageControl(page,nullptr,"SELECT_LANGUAGE",1);
    }
    beforeOptionsExitCheck();
    if (displayOnly || exitNow) {
        writes(1);
        if (displayOnly) saveOptions<false>();
        else { saveOptions<true>(); saveOptions<true>(); }
    }
}
int persisted() { return GetPrivateProfileIntW(L"System",L"Language",99,ini.c_str()); }
void enter() {
    field<void**>(row,0x5C)=items+2;
    void* r=row;
    appendLanguageOption(page,nullptr,&r);
    initLanguageControl(page,nullptr,"SELECT_LANGUAGE",active()->nativeSlot);
    VERIFY(options.open() && options.onOptionsThread() && rowCount(row,3) && field<int>(row,0x50)==int(active()->lang));
}
void frame(AppLang target, bool leaving=false, bool display=false) {
    const auto old=active();
    auto* previous=global<d3dx::Font*>(0x3CDAB0);
    const auto previousInfo=field<void*>(page,0xD8);
    const int n=saved, before=persisted();
    exitNow=leaving;
    displayOnly=display;
    requested=doDefault ? int(old->lang) : int(target);
    updateOptions();
    auto s=active();
    VERIFY(s->lang==target && options.requested==target && field<int>(row,0x50)==int(target));
    VERIFY(s->epoch==old->epoch+unsigned(old->lang!=target) && field<int>(settings,0x17C)==s->nativeSlot);
    VERIFY(resources.valid(s->deviceEpoch) && s->menu->deviceEpoch==s->deviceEpoch);
    VERIFY((global<void*>(fontSlots)==image+0x100)==(target!=AppLang::Zh));
    VERIFY((previous!=global<d3dx::Font*>(0x3CDAB0))==(old->lang!=target));
    VERIFY((previousInfo!=field<void*>(page,0xD8))==(old->lang!=target));
    VERIFY(saved-n==(leaving?2:display?1:0) && options.open()!=leaving);
    VERIFY(persisted()==(leaving?int(target):before));
    VERIFY(!preparingLocale && !readDepth && !preparedD3dx);
    for (auto id : {ui::SELECT_LANGUAGEId,ui::DIFFICULTYId,37u,25u}) {
        auto kind=resolveLabel(*s,MenuContext::Settings,menuTokens[id].data()).kind;
        VERIFY(kind==(target==AppLang::Zh?LabelKind::SpritePlacement:LabelKind::NativeBytes));
    }
    for (unsigned id=293;id<325;++id) {
        const auto input=ui::display(old->lang,id);
        const auto label=resolveLabel(*s,MenuContext::None,input);
        VERIFY(menuTokenId(input)==int(id) && label.kind==LabelKind::SpritePlacement);
        VERIFY(label.texture==s->menu->languages[int(target)].pages[0]);
    }
    const auto border=resolveLabel(*s,MenuContext::Settings,"BORDERLESS");
    VERIFY(border.kind==LabelKind::SpritePlacement && border.texture==s->menu->languages[int(target)].pages[0]);
    if (leaving) { VERIFY(!languageRow && !optionsControl); free(items[2]); }
}
void gameWorker() {
    VERIFY(GetCurrentThreadId()!=startupId);
    using L=AppLang;
    enter();
    frame(L::Eng); frame(L::Jpn); frame(L::Zh);
    VERIFY(hint[0]!=hint[1] && hint[1]!=hint[2] && hint[0]!=hint[2]);
    frame(L::Zh,true);
    enter(); frame(L::Eng,false,true); frame(L::Eng,true);
    enter(); frame(L::Jpn,true);
    enter();
    SetEvent(resetReady);
    VERIFY(WaitForSingleObject(resetDone,30000)==WAIT_OBJECT_0);
    VERIFY(active()->deviceEpoch==1 && !deviceLost && options.onOptionsThread());
    exitNow=false; requested=2;
    { LocalizedRead guard; updateOptions(); VERIFY(active()->lang==L::Jpn && options.requested==L::Zh); }
    frame(L::Zh);
    auto info=field<void*>(page,0xD8);
    field<int>(info,0x50)=1;
    requested=1; updateOptions();
    VERIFY(active()->lang==L::Zh && options.requested==L::Zh && field<int>(row,0x50)==2);
    field<int>(info,0x50)=0;
    doDefault=true; frame(L::Eng); doDefault=false;
    frame(L::Zh,true);
    enter(); frame(L::Jpn);
    VERIFY(options.onExitOptions(false) && active()->lang==L::Zh && persisted()==2);
    free(items[2]);
}
} // namespace fixture
BYTE* i18n::hostAddress(DWORD rva) {
    using namespace fixture;
    switch (rva) {
#define BIND(addr, f) case addr: return reinterpret_cast<BYTE*>(&f)
        BIND(0x12CD13,alloc); BIND(0x034DB0,construct); BIND(0x034FA0,append);
        BIND(0x01F960,pushRow); BIND(0x04C9B0,fixture::select); BIND(0x028730,defaults);
        BIND(0x089FE0,update); BIND(0x028790,save); BIND(0x11DFF0,makeInfo);
        BIND(0x11E240,destruct); BIND(0x12C38E,free); BIND(0x11E740,fixture::load);
        BIND(0x003F50,copy); BIND(0x11EAA0,updateInfoFixture); BIND(0x0769C0,bitmap);
        BIND(0x119D30,texture); BIND(0x10E590,release); BIND(0x12CF2D,free);
        BIND(0x113690,recalculate);
#undef BIND
        case 0x185B08: return image+rva;
        default: fprintf(stderr,"Unexpected host RVA %lx\n",rva); std::abort();
    }
}
int wmain(int argc, wchar_t** argv) {
    using namespace fixture;
    VERIFY(argc==3);
    setvbuf(stdout,nullptr,_IONBF,0);
    startupId=GetCurrentThreadId();
    std::string error;
    auto catalog=Catalog::load(argv[1],error,true);
    VERIFY(catalog);
    std::ifstream input(argv[2],std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(input)),{});
    std::vector<BYTE> memory(kImageSize);
    gameImage=image=memory.data();
    StockImage stock(bytes,image);
    memcpy(image,stock.mapped.data(),memory.size());
    for (const auto& hook : optionsHooks) {
        stock.match(hook.rva,hook.span);
        if (hook.kind==PatchKind::Call) VERIFY(image[hook.rva]==0xE8 && hook.rva+5+global<DWORD>(hook.rva+1)==hook.originalTarget);
    }
    auto folder=fs::temp_directory_path()/("mbaacc-options-"+std::to_string(startupId)+"-"+std::to_string(GetTickCount64()));
    VERIFY(fs::create_directories(folder/"System"));
    ini=folder/"System/_App.ini";
    VERIFY(WritePrivateProfileStringW(L"System",L"Language",L"2",ini.c_str()));
    auto first=std::make_shared<LocaleSnapshot>(languageIni.read(folder.c_str(),AppLang::Jpn),1,0,catalog);
    VERIFY(first->lang==AppLang::Zh);
    localeLog=[](const char* msg) noexcept { fputs(msg,stdout); };
    sceneRoute=routeScene;
    options.initialize(first,{beginSwitch,prepareSwitch,validateSwitch,nullptr,finishSwitch,setLanguageControl,applySwitch});
    global<void*>(0x1BB170)=settings;
    global<void*>(optionsPage)=page;
    field<BYTE*>(row,0)=image+0x1835B4;
    global<BYTE*>(0x1835B4+0x44)=hostAddress(0x034FA0);
    field<void**>(row,0x58)=items; field<void**>(row,0x60)=items+3;
    field<int>(values[1],0x30)=1;
    auto info=static_cast<BYTE*>(alloc(0x104));
    field<void*>(page,0xD8)=info;
    field<int>(info,0)=1;
    field<float>(info,0x100)=1;
    copy(info+0x20,nullptr,"SELECT_LANGUAGE",15);
    copy(info+0x38,nullptr,"",0);
    for (unsigned i=0;i<4;++i) global<void*>(fontSlots+4*i)=image+0x100+i*4;
    global<void*>(fontEx)=image+0x130; global<void*>(fontExEng)=image+0x134;
    startupResume=updateResume=exitResume=slotResume=postResume=reinterpret_cast<BYTE*>(&resume);
    optionsAux=image+0x41E974; apmOne=image+0x1BC368;
    afterFonts=startupBanks; beforeFontsReleased=shutdownBanks;
    bootSlot();
    afterStockLoad();
    VERIFY(fontsLive && textures==4);
    auto d3d=Direct3DCreate9(D3D_SDK_VERSION);
    auto hwnd=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,640,480,nullptr,nullptr,nullptr,nullptr);
    D3DPRESENT_PARAMETERS params{};
    params.Windowed=TRUE; params.SwapEffect=D3DSWAPEFFECT_DISCARD; params.hDeviceWindow=hwnd;
    auto& device=global<IDirect3DDevice9*>(0x3CDB08);
    VERIFY(d3d && hwnd && SUCCEEDED(d3d->CreateDevice(0,D3DDEVTYPE_HAL,hwnd,
        D3DCREATE_SOFTWARE_VERTEXPROCESSING|D3DCREATE_MULTITHREADED,&params,&device)));
    auto d3dxDll=LoadLibraryW(L"d3dx9_36.dll");
    VERIFY(d3dxDll);
    global<FARPROC>(0x16B3F4)=GetProcAddress(d3dxDll,"D3DXCreateFontA");
    auto& font=global<d3dx::Font*>(0x3CDAB0);
    VERIFY(SUCCEEDED(d3dx::createFontA(device,12,6,400,1,FALSE,128,4,0,0,"",&font)));
    resetReady=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    resetDone=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    std::thread worker(gameWorker);
    VERIFY(WaitForSingleObject(resetReady,30000)==WAIT_OBJECT_0);
    VERIFY(!options.onOptionsThread() && !options.onSelectionChanged(1));
    onD3dBeforeReset();
    VERIFY(deviceLost && SUCCEEDED(device->Reset(&params)));
    afterReset(S_OK);
    SetEvent(resetDone); worker.join();
    CloseHandle(resetReady); CloseHandle(resetDone);
    destroyInfo(field<void*>(page,0xD8));
    restoreStockFonts();
    VERIFY(!fontsLive && !active()->menu && releases==4 && !font->Release());
    // Verify Drama Enter vs 2P-START suppression and VK_RIGHT direction mapping.
    {
        BYTE portsBuf[2][0x2C]{};
        const BYTE* ports[] = {portsBuf[0], portsBuf[1]};
        portsBuf[1][3] = 3; // DIK_RETURN mapped to 2P START simultaneously with VK_RETURN
        const auto enterEvent = dramaInput(ports, 1, 1);
        VERIFY(enterEvent.button == 1 && enterEvent.side == 0 && enterEvent.held);
        const auto pad2pStart = dramaInput(ports, 0, 0);
        VERIFY(pad2pStart.button == 2 && pad2pStart.side == 1 && pad2pStart.held);
        portsBuf[1][3] = 0;
        const auto rightEvent = dramaInput(ports, 32, 32);
        VERIFY(rightEvent.direction == 6 && !rightEvent.button && rightEvent.held);
    }
    // Verify ScopedSpriteState saves and restores both blend (0x1CB62E) and filter (0x1CB62F).
    {
        gameImage[0x1CB62E] = 5;
        gameImage[0x1CB62F] = 7;
        {
            ScopedSpriteState guard(gameImage, 3, 1);
            VERIFY(gameImage[0x1CB62E] == 3 && gameImage[0x1CB62F] == 1);
        }
        VERIFY(gameImage[0x1CB62E] == 5 && gameImage[0x1CB62F] == 7);
    }
    device->Release(); d3d->Release(); DestroyWindow(hwnd); FreeLibrary(d3dxDll);
    fs::remove(ini); fs::remove(ini.parent_path()); fs::remove(folder);
    printf("PASS x86 startup/worker, Zh-Eng-Jpn-Zh, save 2/1/0/2, cancel, Default, ChangeScreen, deferred + rollback, D3DX9 Reset; updates=%d loads=%d recalc=%d saves=%d errors=0\n",updates,loads,recalc,saved);
}

