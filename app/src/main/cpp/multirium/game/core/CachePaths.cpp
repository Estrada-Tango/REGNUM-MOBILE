#include "CachePaths.h"
#include <algorithm>
#include <dirent.h>
#include <sys/stat.h>
#include <fstream>
#include <sstream>
#include <set>
namespace CachePaths {
namespace {
std::string Fold(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return s;
}
std::string Trim(const std::string& s) {
    auto b=s.find_first_not_of(" \t\r\n"), e=s.find_last_not_of(" \t\r\n");
    return b==std::string::npos ? std::string{} : s.substr(b,e-b+1);
}
bool Stat(const std::string& path, bool directory) {
    struct stat s{};
    return lstat(path.c_str(), &s)==0 && (directory ? S_ISDIR(s.st_mode) : S_ISREG(s.st_mode));
}
}
std::string Normalise(const std::string& inputPath) {
    // Native LoadLevel sanitizes CR/LF into spaces before passing manifest paths.
    const auto end=inputPath.find_last_not_of(" \t\r\n");
    if(end==std::string::npos) return {};
    const auto path=inputPath.substr(0,end+1);
    if (path.empty() || path.size()>4096 || path.front()=='/' || path.front()=='\\' || path.find(':')!=std::string::npos) return {};
    std::string p=path; std::replace(p.begin(),p.end(),'\\','/');
    std::istringstream input(p); std::string part, result;
    while(std::getline(input,part,'/')) {
        if(part.empty() || part==".") continue;
        if(part==".." || part.size()>255 || std::any_of(part.begin(),part.end(),[](unsigned char c){return c<32 || c==127;})) return {};
        if(!result.empty()) result+='/';
        result+=part;
    }
    return result;
}
std::string Absolute(const std::string& root,const std::string& relative) {
    if(root.empty() || relative.empty()) return {};
    return root+(root.back()=='/'?"":"/")+relative;
}
std::string Resolve(const std::string& root,const std::string& path) {
    const auto normal=Normalise(path); if(root.empty() || normal.empty()) return {};
    std::string current=root, result, part; std::istringstream in(normal);
    while(std::getline(in,part,'/')) {
        const bool directory=in.peek()!=std::char_traits<char>::eof();
        std::string name=part;
        if(!Stat(Absolute(current,part),directory)) {
            DIR* d=opendir(current.c_str()); if(!d) return {};
            const auto folded=Fold(part); unsigned matches=0;
            while(auto* e=readdir(d)) {
                if(Fold(e->d_name)==folded) { name=e->d_name; ++matches; }
            }
            closedir(d);
            if(matches!=1 || !Stat(Absolute(current,name),directory)) return {};
        }
        current=Absolute(current,name);
        if(!result.empty()) result+='/';
        result+=name;
    }
    return result;
}
// Only app-owned bootstrap/UI assets may fall back to APK. World resources
// (IDE/IPL/IMG/SCM/handling/texture archives) must come from the selected cache.
std::string PackagedAssetKey(const std::string& path) {
    auto key=Fold(Normalise(path));
    const auto starts=[&](const char* prefix){return key.rfind(prefix,0)==0;};
    if(starts("text/") || starts("fonts/") || starts("images/") ||
       starts("xml/") || starts("json/") || starts("socialclub/") || starts("social club/") ||
       starts("textures/fonts/") || starts("audio/android/") || key=="audio/audio_data.xml" ||
       key=="assetfile.txt" || key=="data/fonts.dat" || key=="data/shopuvs.dat" || starts("data/touchdefault") ||
       starts("data/360default")) return key;
    return {};
}
bool NewCache(const char* root) { return root && !Resolve(root,"models/imglist.dat").empty(); }
static ImageList ReadList(const std::string& root,const char* manifestName,const char* extension,size_t capacity,size_t nameCapacity) {
    ImageList out;
    const auto manifest=Resolve(root,manifestName);
    std::ifstream in(Absolute(root,manifest),std::ios::binary|std::ios::ate);
    if(!in) { out.error=std::string(manifestName)+" missing/unreadable"; return out; }
    const auto size=in.tellg();
    if(size<0 || size>1024*1024) {out.error="manifest exceeds 1 MiB"; return out;}
    in.seekg(0);
    std::string line; size_t lineNo=0; std::set<std::string> seen;
    auto fail=[&](const std::string& reason){out.error="line "+std::to_string(lineNo)+": "+reason; out.paths.clear();};
    while(std::getline(in,line)) {
        ++lineNo;
        if(lineNo>4096 || line.size()>4096) {fail("manifest too large");return out;}
        if(lineNo==1 && line.compare(0,3,"\xef\xbb\xbf")==0) line.erase(0,3);
        line=Trim(line);
        if(line.empty() || line[0]=='#' || line[0]==';' || line.compare(0,2,"//")==0) continue;
        // Supported provisional grammar: one relative .img path, optionally prefixed IMG.
        if(line.size()>4 && Fold(line.substr(0,3))=="img" && (line[3]==' ' || line[3]=='\t')) line=Trim(line.substr(4));
        if(line.size()>=2 && line.front()=='"' && line.back()=='"') line=line.substr(1,line.size()-2);
        const auto normal=Normalise(line);
        const std::string suffix(extension);
        if(normal.size()<=suffix.size() || Fold(normal.substr(normal.size()-suffix.size()))!=suffix) {fail("unsupported manifest record");return out;}
        const auto resolved=Resolve(root,normal);
        if(resolved.empty()) {fail("missing archive "+normal);return out;}
        if(resolved.size()>=nameCapacity) {fail("archive path exceeds descriptor size");return out;}
        if(!seen.insert(Fold(resolved)).second) {fail("duplicate archive "+resolved);return out;}
        if(out.paths.size()>=capacity) {fail("archive capacity "+std::to_string(capacity)+" exceeded");return out;}
        out.paths.push_back(resolved);
    }
    if(in.bad() || out.paths.empty()) {fail("empty/unreadable IMG manifest");}
    return out;
}
ImageList ReadImages(const std::string& root,size_t capacity,size_t nameCapacity) {return ReadList(root,"models/imglist.dat",".img",capacity,nameCapacity);}
ImageList ReadArchives(const std::string& root) {return ReadList(root,"Textures/archives.dat",".astc_arc",128,4096);}
}
