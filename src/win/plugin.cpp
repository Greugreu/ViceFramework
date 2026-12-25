#include "vise_host.hpp"
#include "stream.hpp"
#include <memory>

namespace {
using namespace vf;
using namespace vf::win;
Bridge bridge{};

fs::path pluginsDir(){
    HMODULE module=nullptr;
    need(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&bridge),&module)!=0,"cannot locate the plugin");
    std::wstring path(32768,L'\0');
    DWORD n=GetModuleFileNameW(module,path.data(),DWORD(path.size()));
    need(n&&n<path.size(),"invalid plugin path");
    path.resize(n);
    return fs::path(path).parent_path();
}
struct Product{
    const Item& item;
    StoreHost<Runtime> store;
    Registration registration;
    ULONGLONG due=0;
    explicit Product(const Item& x,Runtime& game,const Pack& pack,const fs::path& dir,Models& library,
                     Stream& stream,Dependencies deps)
        :item(x),store(bridge,game,pack,dir,library,stream,deps){}
    void tick(ULONGLONG now){
        auto& current=registration.state();
        if(current.phase==Phase::failed||now<due)return;
        auto old=current.phase;
        registration.tick(store,item,item.source==Source::modmee||item.source==Source::kit?3600:900);
        switch(current.phase){
        case Phase::listed:
            if(old!=Phase::listed)bridge.msg("listed %s",describe(item).c_str());
            due=now+5000+item.sku%500;
            break;
        case Phase::failed:
            bridge.msg("%s [%08X] withheld: %s",item.key().c_str(),item.sku,current.reason.c_str());
            break;
        case Phase::staged:
        case Phase::waiting:
            if(current.attempts==10||current.attempts==120||current.attempts==600)
                bridge.msg("%s [%08X] %s",item.key().c_str(),item.sku,current.reason.c_str());
            due=now+(current.attempts<40?50:250);
            break;
        }
    }
};
class Session{
    const fs::path plugins_;
    Library library_;
    Runtime game_;
    Models models_;
    LooseStream stream_;
    std::vector<std::unique_ptr<Product>> products_;
public:
    Session():plugins_(pluginsDir()),game_{bridge.base,&bridge},stream_(bridge.base){
        const auto root=plugins_/"ViceFramework"/"packs";
        if(!plainDir(root)){
            bridge.msg("No ordinary ViceFramework/packs folder. Nothing loaded.");return;
        }
        library_=scan(root);
        for(const auto& e:library_.errors)bridge.msg("skipped: %s",e.c_str());
        const Dependencies deps{GetModuleHandleW(L"ShopStock.asi")!=nullptr,
            GetModuleHandleW(L"SarongMaxi.asi")!=nullptr, GetModuleHandleW(L"modmee.asi")!=nullptr};
        for(auto& pack:library_.packs)for(auto& x:pack.items)
            products_.push_back(std::make_unique<Product>(x,game_,pack,plugins_,models_,stream_,deps));
        bridge.msg("loaded %zu packs, %zu products, %zu validation errors",library_.packs.size(),
                   products_.size(),library_.errors.size());
    }
    void tick(ULONGLONG now){
        if(game_.base!=bridge.base)throw Error("target image changed");
        for(auto& product:products_)product->tick(now);
    }
    ~Session(){
        // Reverse order keeps shared lists intact on normal shutdown.
        for(auto it=products_.rbegin();it!=products_.rend();++it){
            auto& p=**it;
            if(p.registration.state().phase!=Phase::failed)p.store.cleanup(p.item,false);
        }
    }
};
// VISE's shutdown callback owns the session lifetime. No game calls in DllMain.
Session* active=nullptr;
bool stopped=false;
ULONGLONG nextTry=0;
void VISE_CALL onTick(void*,double){
    const auto now=GetTickCount64();
    if(stopped||now<nextTry)return;
    nextTry=now+40;
    try{
        if(!bridge.ready()){nextTry=now+500;return;}
        if(!active)active=new Session;
        active->tick(now);
    }catch(const std::exception& e){
        bridge.msg("disabled: %s",e.what());stopped=true;
    }catch(...){bridge.msg("disabled after unexpected error");stopped=true;}
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* api,vise_plugin_info_v1* info){
    if(!info||!service(api)||!api->invoke_native)return VISE_ERR_ABI_MISMATCH;
    if(bridge.api)return VISE_ERR_ALREADY_REGISTERED;
    *info={sizeof *info,VISE_ABI_MAJOR,VISE_ABI_MINOR,view("ViceFramework"),view("0.1.0"),view("ViceFramework")};
    bridge.api=api;
    auto r=api->register_tick(api->ctx,onTick,nullptr,&bridge.tick);
    if(r!=VISE_OK){bridge={};return r;}
    bridge.msg("%s preview, waiting for build 1.0.2.1 and VISE services",version);
    return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* api){
    if(!api||api!=bridge.api)return;
    if(vise_handle_valid(bridge.tick))api->unregister_tick(api->ctx,bridge.tick);
    delete active;active=nullptr;bridge={};stopped=false;nextTry=0;
}
