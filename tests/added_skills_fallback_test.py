"""Exercise the production fallback with native and extended skill counts."""
from pathlib import Path
import subprocess
import tempfile
root = Path(__file__).resolve().parents[1]
source = (root / 'src/item_slot_hooks.cpp').read_text()
start = source.index('bool hidden_skills_use_native_menu(')
end = source.index('\n}\n', start) + 3
fixture = r'''
#include <cassert>
#include <algorithm>
#include <cstring>
#include <map>
#include <cstdint>
using u8=unsigned char; using u32=unsigned; using u64=uint64_t; using f32=float;
constexpr u64 tag(const char* p){u64 v=0;while(*p)v=v*131+*p++;return v;}
#define MULTI_CHAR(x) tag(#x)
#define JKR_NEW new
namespace JGeometry { template<class T> struct TBox2 {TBox2(T,T,T,T){}}; }
struct J2DPane {
    u64 tag; bool visible=true; std::map<u64,J2DPane*> children;
    J2DPane(u64 t=0,JGeometry::TBox2<float> b={0,0,0,0}):tag(t){}
    virtual ~J2DPane(){for(auto& p:children)delete p.second;}
    J2DPane* search(u64 t){auto it=children.find(t);return it==children.end()?nullptr:it->second;}
    void hide(){visible=false;} void show(){visible=true;}
    void appendChild(J2DPane* p){children[p->tag]=p;}
};
constexpr int HBIND_LEFT=0, VBIND_TOP=0;
void* mDoExt_getMesgFont(){return nullptr;}
struct J2DTextBox : J2DPane {
    char text[256]{};
    J2DTextBox(u64 tag,JGeometry::TBox2<float> b,void*,const char*,int,int,int):J2DPane(tag,b){}
    void setFont(void*){} void setFontSize(float,float){}
};
bool messagesAvailable=true;
const char* text_box_string(J2DTextBox* box){return box->text;}
struct Message {
    void getString(int id,J2DTextBox* box,void*,void*,void*,int) {
        assert(id==1730); std::strcpy(box->text,messagesAvailable ? "Flurry Rush" : "");
    }
} message;
struct dSv_event_flag_c { inline static u32 saveBitLabels[345]{}; };
unsigned nativeCount=0, eventCalls=0;
bool dComIfGs_isEventBit(u32){return eventCalls++ % 7 < nativeCount;}
struct Cursor {void offPlayAnime(int){}};
struct Stick {bool checkUpTrigger(){return false;} bool checkDownTrigger(){return false;}};
struct dMenu_Skill_c {
    void* mpArchive=this; Message* mpString=&message;
    J2DPane *mpMenuScreen=nullptr, *mpParent=nullptr, *mpIconScreen=nullptr;
    J2DPane* mpLetterParent[7]{}; Cursor* mpDrawCursor=nullptr; Stick* mpStick=nullptr;
    unsigned mTotalSkillNum=0, count=0, mProcess=0, mIndex=0, mSkillNum=0;
    unsigned labels=0,cursors=0,queries=0,mStatus=0;
    void changeActiveColor(){assert(mIndex<7);}
    unsigned getSkillNum(){++queries;return count;}
    void setAButtonString(unsigned x){assert(x==0x40c);++labels;}
    void setCursorPos(){assert(mIndex<7);++cursors;}
};
struct Input {int value=0, selected=0; dMenu_Skill_c* menu=nullptr; bool dpadUpHeld=false,dpadDownHeld=false;} s_hiddenSkillInput;
constexpr int MOD_OK=0;
void* mod_ctx=nullptr;
bool essentialsLoaded=false;
int mock_get_service(void*, const char* id, int major, int minor, const void** out) {
    assert(std::strcmp(id,"com.dusklight.twilit_essentials.collection")==0);
    assert(major==1 && minor==0);
    *out=essentialsLoaded ? &essentialsLoaded : nullptr;
    return essentialsLoaded ? MOD_OK : 1;
}
struct Host {decltype(&mock_get_service) get_service;} host{mock_get_service};
Host* svc_host=&host;
'''
fixture += source[source.index('unsigned hidden_skill_native_count('):source.index('JGeometry::TBox2<f32> hidden_skill_row_bounds(')]
fixture += source[start:end]
fixture += r'''
struct ModContext {};
enum HookAction {HOOK_CONTINUE,HOOK_SKIP_ORIGINAL};
namespace mods {template<class T> T arg(void* p,int){return static_cast<T>(p);}}
unsigned overlayCalls=0,promptCalls=0;
void ensure_hidden_skills_overlay(dMenu_Skill_c*){++overlayCalls;}
void refresh_collect_prompt_width(J2DPane*){++promptCalls;}
'''
draw_start=source.index('HookAction before_skill_draw(')
draw_end=source.index('\n}\n',draw_start)+3
fixture += source[draw_start:draw_end]
fixture += r'''
constexpr int PAD_1=0, Z2SE_SY_CURSOR_ITEM=0;
struct mDoCPd_c {
    inline static bool up=false,down=false,back=false;
    static bool getHoldUp(int){return up;} static bool getHoldDown(int){return down;}
    static bool getTrigB(int){return back;}
};
struct Fader {int getStatus(){return 1;}} fader;
struct mDoGph_gInf_c {static Fader* getFader(){return &fader;}};
struct Audio {template<class... T> void seStart(T...){}} audio;
Audio* Z2GetAudioMgr(){return &audio;}
'''
wait_start=source.index('HookAction before_skill_wait_move(')
wait_end=source.index('void after_skill_create(',wait_start)
fixture += source[wait_start:wait_end]
fixture += r'''
int main(){
    assert(!hidden_skills_use_native_menu(nullptr));
    // Native construction initializes the archive, but not screen pointers.
    // Poison them so any premature search fails instead of hiding the bug.
    dMenu_Skill_c loading; loading.mpArchive=nullptr;
    loading.mpMenuScreen=reinterpret_cast<J2DPane*>(uintptr_t(1));
    loading.mpIconScreen=reinterpret_cast<J2DPane*>(uintptr_t(1));
    assert(!hidden_skills_use_native_menu(&loading));
    assert(before_skill_draw(nullptr,&loading,nullptr,nullptr)==HOOK_CONTINUE);
    assert(before_skill_draw(nullptr,nullptr,nullptr,nullptr)==HOOK_CONTINUE);
    assert(loading.queries==0 && eventCalls==0 && overlayCalls==0 && promptCalls==0);
    for(unsigned n=0;n<=7;++n){
        J2DPane screen,parent,icons;
        dMenu_Skill_c m; m.mpMenuScreen=&screen; m.mpParent=&parent; m.mpIconScreen=&icons;
        nativeCount=n;eventCalls=0;m.count=m.mTotalSkillNum=n;
        assert(!hidden_skills_use_native_menu(&m));
        assert(screen.children.empty());
        m.count=n+1; // Includes partially unlocked native skill sets.
        assert(hidden_skills_use_native_menu(&m));
        auto queries=m.queries;m.count=n;
        assert(hidden_skills_use_native_menu(&m));assert(m.queries==queries);
        assert(m.labels==0 && m.cursors==0); // Untouched when no HD overlay existed.
    }
    // The supported extension is recognized with zero through seven native skills.
    essentialsLoaded=true;
    for(unsigned n=0;n<=7;++n){
        J2DPane screen; dMenu_Skill_c m; m.mpMenuScreen=&screen;
        nativeCount=n;eventCalls=0;m.count=m.mTotalSkillNum=n+1;
        m.mSkillNum=std::min(n+1,7u);
        assert(hidden_skill_essentials_entry(&m));
        assert(!hidden_skills_use_native_menu(&m));
        assert(hidden_skill_visible_count(&m)==n+1);
        s_hiddenSkillInput.selected=n;
        assert(hidden_skill_selected(&m)==n);
        assert(m.mIndex==0); // Eighth selection never enters native state.
        s_hiddenSkillInput.selected=99;
        assert(hidden_skill_selected(&m)==n);
        s_hiddenSkillInput.selected=-1;
        assert(hidden_skill_selected(&m)==0);
        auto* probe=static_cast<J2DTextBox*>(screen.search(MULTI_CHAR('hd_hsep')));
        assert(probe && !probe->visible);
        probe->text[0]=0;
        assert(!hidden_skill_essentials_entry(&m));
        std::strcpy(probe->text,"Flurry Rush");
        ++m.count; ++m.mTotalSkillNum;
        assert(!hidden_skill_essentials_entry(&m)); // Unknown additional mod.
        assert(hidden_skills_use_native_menu(&m));
    }
    {
        J2DPane screen; dMenu_Skill_c m; Cursor cursor; m.mpDrawCursor=&cursor;
        m.mpMenuScreen=&screen; m.count=m.mTotalSkillNum=8; m.mSkillNum=7;
        nativeCount=7;eventCalls=0;s_hiddenSkillInput={};
        for(int i=0;i<10;++i){
            mDoCPd_c::down=true;
            assert(before_skill_move(nullptr,&m,nullptr,nullptr)==HOOK_SKIP_ORIGINAL);
            const int expected=std::min(i+1,7);
            assert(s_hiddenSkillInput.selected==expected && m.mIndex==0);
            before_skill_move(nullptr,&m,nullptr,nullptr); // Held D-pad does not repeat.
            assert(s_hiddenSkillInput.selected==expected);
            mDoCPd_c::down=false;before_skill_move(nullptr,&m,nullptr,nullptr);
        }
        for(int i=0;i<10;++i){
            mDoCPd_c::up=true;before_skill_move(nullptr,&m,nullptr,nullptr);
            assert(s_hiddenSkillInput.selected==std::max(6-i,0) && m.mIndex==0);
            mDoCPd_c::up=false;before_skill_move(nullptr,&m,nullptr,nullptr);
        }
        mDoCPd_c::back=true;before_skill_move(nullptr,&m,nullptr,nullptr);
        assert(m.mStatus==3);mDoCPd_c::back=false;
        essentialsLoaded=false;
        assert(before_skill_move(nullptr,&m,nullptr,nullptr)==HOOK_CONTINUE);
    }
    essentialsLoaded=false;
    J2DPane screen,parent,icons;
    auto* overlay=new J2DPane(MULTI_CHAR('hd_hsov'));screen.appendChild(overlay);
    dMenu_Skill_c m;m.mpMenuScreen=&screen;m.mpParent=&parent;m.mpIconScreen=&icons;
    parent.hide();icons.hide();m.count=7;m.mTotalSkillNum=8;m.mIndex=7;
    nativeCount=7;eventCalls=0;s_hiddenSkillInput.value=1;
    assert(hidden_skills_use_native_menu(&m));
    assert(!overlay->visible && parent.visible && icons.visible);
    assert(m.labels==1 && m.cursors==0 && s_hiddenSkillInput.value==0);
}
'''
# Every custom Skills entry point must yield before changing native state.
for fn in ['ensure_hidden_skills_overlay','before_skill_wait_move','after_skill_create','after_skill_move','before_skill_draw']:
    body=source.split(fn+'(',1)[1].split('\n}\n',1)[0]
    assert body.index('menu->mpArchive == nullptr') < body.index('hidden_skills_use_native_menu(menu)'), fn
with tempfile.TemporaryDirectory() as tmp:
    cpp=Path(tmp)/'test.cpp';cpp.write_text(fixture);exe=Path(tmp)/'test'
    subprocess.run(['c++','-std=c++20','-Wno-multichar',str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: Essentials extension recognition, independent bounded selection, missing-service/message fallback,  loading-phase guards, draw callback, added-skill detection, partial unlocks, menu-session latch, and native restoration')
