#include "viceframework.hpp"
#include <fstream>
#include <sstream>
#include <cstring>
#include <bit>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
namespace vf {
std::string utf8(const fs::path& path){
    auto s=path.u8string();return {reinterpret_cast<const char*>(s.data()),s.size()};
}
namespace{
bool ordinary(const fs::path& x,bool directory){
    std::error_code ec;
    fs::path p=fs::absolute(x,ec);
    if(ec||p.empty()||p.lexically_normal()!=p)return false;
    auto first=true;
    for(;;){
        auto status=fs::symlink_status(p,ec);
        if(ec||fs::is_symlink(status)||((!first||directory)?!fs::is_directory(status):!fs::is_regular_file(status)))return false;
#ifdef _WIN32
        auto attrs=GetFileAttributesW(p.c_str());
        if(attrs==INVALID_FILE_ATTRIBUTES||(attrs&FILE_ATTRIBUTE_REPARSE_POINT))return false;
#endif
        auto parent=p.parent_path();
        if(parent==p||parent.empty())return true;
        first=false;p=std::move(parent);
    }
}
Id little(const unsigned char* b){
    return Id(b[0])|(Id(b[1])<<8)|(Id(b[2])<<16)|(Id(b[3])<<24);
}
Asset readAsset(const fs::path& path,std::string stem){
    const auto name=stem+".zdd";
    need(plainFile(path),"missing or redirected model "+name);
    std::error_code ec;
    auto n=fs::file_size(path,ec);
    need(!ec&&n>=160&&n<=64ull*1024*1024,"size out of range for "+name);
    Asset a{path,std::move(stem),n,{}};
    std::ifstream in(path,std::ios::binary);
    need(bool(in.read(reinterpret_cast<char*>(a.header.data()),a.header.size())),"cannot read "+name);
    auto h=a.header.data();
    need(!std::memcmp(h,"RSC8",4),"expected loose RSC8 data in "+name);
    Id profile=little(h+4),system=little(h+8),gpu=little(h+12);
    need(profile==0x1fb1u&&(system&15)==11&&(gpu&15)==1,"expected an uncompressed B1 garment resource in "+name);
    need((system&~15u)>=128&&(gpu&~15u)&&16ull+(system&~15u)+(gpu&~15u)==n,"resource section sizes disagree in "+name);
    return a;
}
}
bool plainFile(const fs::path& path){return ordinary(path,false);}
bool plainDir(const fs::path& path){return ordinary(path,true);}
std::string readText(const fs::path& path,size_t limit){
    const std::string name=utf8(path.filename());
    need(plainFile(path),"missing or redirected file "+name);
    std::error_code ec;
    const auto bytes=fs::file_size(path,ec);
    need(!ec&&bytes>0&&bytes<=limit,"file empty or too large: "+name);
    std::string out(size_t(bytes),'\0');std::ifstream f(path,std::ios::binary);
    need(bool(f.read(out.data(),std::streamsize(out.size())))&&f.peek()==std::char_traits<char>::eof(),"read failed: "+name);
    need(out.find('\0')==std::string::npos,"unexpected NUL byte in "+name);
    return out;
}
void validateModel(const Model& m){
    for(auto& a:m.files){
        auto now=readAsset(a.path,a.stem);
        need(now.size==a.size&&now.header==a.header,"asset changed during loading: "+a.stem);
        need(utf8(a.path).size()<=250,"move the pack to a shorter path for "+a.stem);
    }
}
void validateAssets(Pack& p){
    std::uintmax_t budget=256ull*1024*1024;
    for(auto& [key,model]:p.models){
        size_t lod=0;
        for(const char* suffix:{"","+hi","+lo"}){
            auto stem=key+suffix;auto path=p.dir/"models"/(stem+".zdd");
            auto asset=readAsset(path,stem);
            need(asset.size<=budget,"models exceed 256 MiB in one pack");
            budget-=asset.size;
            model.files[lod++]=std::move(asset);
        }
        validateModel(model);
    }
}
Pack readPack(const fs::path& path){
    std::error_code ec;fs::path dir=fs::absolute(path,ec).lexically_normal();
    if(!dir.has_filename()&&dir!=dir.root_path())dir=dir.parent_path();
    need(!ec&&plainDir(dir),"expected a regular pack folder");
    Pack p=parse(readText(dir/"wardrobe.json"),dir);
    need(utf8(dir.filename())==p.id,"folder must have the same name as namespace "+p.id);
    validateAssets(p);return p;
}
Library scan(const fs::path& root){
    Library result;
    need(plainDir(root),"no regular packs directory");
    std::vector<fs::path> paths;
    size_t visited=0;
    for(const auto& e:fs::directory_iterator(root)){
        need(++visited<=256,"too many entries in packs directory");
        auto key=utf8(e.path().filename());
        if(key.empty()||key[0]=='.'||key[0]=='_')continue;
        if(!plainDir(e.path())){
            if(!plainFile(e.path())||e.path().extension()==".json")result.errors.push_back(key+": expected an ordinary pack directory");
            continue;
        }
        need(paths.size()<maxPacks,"more than 64 pack directories");
        paths.push_back(e.path());
    }
    std::sort(paths.begin(),paths.end());
    std::vector<Pack> in;
    for(const auto& dir:paths){
        try{in.push_back(readPack(dir));}
        catch(const std::exception& e){result.errors.push_back(utf8(dir.filename())+": "+e.what());}
    }
    auto resolved=resolve(std::move(in));
    resolved.errors.insert(resolved.errors.begin(),result.errors.begin(),result.errors.end());
    return resolved;
}

namespace {
bool hashField(std::string_view s){
    return s.size()==64&&s.find_first_not_of("0123456789abcdef")==s.npos;
}
std::map<std::string,std::string> metaLines(const std::string& data){
    std::istringstream in(data);std::string line;
    std::map<std::string,std::string> values;
    bool started=false,ended=false;
    while(std::getline(in,line)){
        if(line.ends_with('\r'))line.pop_back();
        if(line.empty())continue;
        if(!started){need(line=="Modmee garment entry 1","unsupported Modmee entry version");started=true;continue;}
        need(!ended,"trailing Modmee fields");
        if(line=="end"){ended=true;continue;}
        auto pos=line.find(' ');
        need(pos!=line.npos&&pos&&values.emplace(line.substr(0,pos),line.substr(pos+1)).second,"invalid or duplicate Modmee field");
    }
    need(ended,"truncated Modmee entry");
    return values;
}
}
ModmeeRef readModmee(const fs::path& plugins,const Item& x){
    need(safeEntry(x.entry),"unsafe Modmee entry ID");
    auto dir=plugins/"modmee_garments"/"library"/actorName(x.actor)/x.entry;
    auto lines=metaLines(readText(dir/"entry.txt"));
    need(lines["id"]==x.entry&&lines["lead"]==actorName(x.actor),"Modmee entry ID or actor mismatch");
    need(hashField(lines["plan_sha256"])&&hashField(lines["fit_sha256"]),"incomplete Modmee entry");
    auto s=lines[x.picture?"picture_kit":"kit"];auto pos=s.find(' ');
    need(pos!=s.npos&&pos>=3&&pos<=24&&hashField(s.substr(pos+1)),"requested Modmee kit is missing or incomplete");
    const auto key=s.substr(0,pos);need(key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789")==key.npos,"unsafe Modmee kit name");
    std::string kit="modmee_imp_"+key+(x.actor==Actor::lucia?"_f":"_m");
    const Id item=joaat(kit);need(item&&item!=UINT32_MAX&&item!=x.sku&&item!=x.base,"Modmee kit ID collision");
    const auto folder=dir/("additem-"+key);
    need(plainFile(folder/"manifest.txt"),"missing Modmee manifest");
    const auto plan=readText(folder/"additem.txt",1024*1024);
    std::istringstream scanPlan(plan);
    bool match=false,sex=false;std::string row;
    while(std::getline(scanPlan,row)){
        if(row.ends_with('\r'))row.pop_back();
        if(row.starts_with("kit ")){
            std::string label,hash,name,extra;std::istringstream words(row);words>>label>>hash>>name;
            if(hash.starts_with("0x")||hash.starts_with("0X"))hash.erase(0,2);
            need(!match&&parseId(hash)==item&&name==kit&&!(words>>extra),"Modmee plan and kit disagree");
            match=true;
        }else if(row.starts_with("sex ")){
            need(!sex&&row==(x.actor==Actor::lucia?"sex 2":"sex 1"),"Modmee target mismatch");sex=true;
        }
    }
    need(match&&sex,"missing Modmee kit or actor confirmation");
    return {x.entry,lines["label"],kit,item,x.actor,x.picture};
}
std::vector<std::string> listModmee(const fs::path& plugins){
    std::vector<std::string> lines;
    for(auto a:{Actor::lucia,Actor::jason}){
        auto dir=plugins/"modmee_garments"/"library"/actorName(a);
        if(!plainDir(dir))continue;
        unsigned limit=0;
        for(auto& d:fs::directory_iterator(dir)){
            need(++limit<=512,"Modmee library scan limit");
            Item x{};x.actor=a;x.entry=utf8(d.path().filename());
            if(!safeEntry(x.entry)||!plainDir(d.path())) continue;
            for(bool picture:{false,true}){
                x.picture=picture;
                try{
                    const auto ref=readModmee(plugins,x);
                    lines.emplace_back(std::string(actorName(a))+" "+ref.entry+" "+(picture?"picture":"plain")+" "+code(ref.key)+" "+ref.label);
                }catch(const Error& e){if(!picture)lines.emplace_back(x.entry+": "+e.what());}
            }
        }
    }
    std::sort(lines.begin(),lines.end());return lines;
}
} // namespace vf
