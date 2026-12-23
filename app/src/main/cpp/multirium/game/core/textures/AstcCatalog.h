#pragma once
#include "AstcArchive.h"
#include "../CachePaths.h"
#include "../ResourceReadAhead.h"
#include <future>
#include <unordered_map>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <deque>
#include <fcntl.h>
#include <unistd.h>
#include <atomic>
#include <sys/resource.h>
namespace AstcArchive {
inline std::string Key(std::string s) {for(char& c:s) if(c>='A'&&c<='Z') c+='a'-'A'; return s;}
struct Located {std::string path; Entry entry;};
struct Catalog {
 std::unordered_map<std::string,Located> textures;
 size_t archives{}, entries{}, animated{}, duplicates{};
 std::string error;
 const Located* Find(const std::string& name) const {auto i=textures.find(Key(name));return i==textures.end()?nullptr:&i->second;}
};
inline Catalog ReadCatalog(const std::string& root) {
 Catalog out; auto list=CachePaths::ReadArchives(root); if(!list.error.empty()){out.error=list.error;return out;}
 // Read independent indices in parallel, merge in original manifest order.
 // No worker mutates the catalog or changes duplicate precedence.
 std::vector<Index> indices(list.paths.size());
 auto read=[&](size_t parity){for(size_t i=parity;i<list.paths.size();i+=2)indices[i]=ReadIndex(CachePaths::Absolute(root,list.paths[i]));};
 std::future<void> other;
 if(list.paths.size()>1&&std::thread::hardware_concurrency()>=4){try{other=std::async(std::launch::async,[&]{read(1);});}catch(const std::system_error&){} }
 read(0);if(other.valid())other.get();else read(1);
 for(size_t i=0;i<list.paths.size();++i) {
  const auto& rel=list.paths[i];auto path=CachePaths::Absolute(root,rel);auto& index=indices[i];
  if(!index.error.empty()){out.error=rel+": "+index.error;out.textures.clear();return out;}
  ++out.archives;
  for(auto& e:index.entries){++out.entries;out.animated+=e.Animated();auto key=Key(e.name); if(out.textures.count(key)) ++out.duplicates; out.textures.insert_or_assign(std::move(key),Located{path,std::move(e)});}
 }
 return out;
}
// Delays are raw file units, not assumed milliseconds. Read a single frame/mip lazily.
inline bool ReadSlice(const Located& loc,unsigned level,unsigned frame,std::vector<unsigned char>& output) {
 const auto& e=loc.entry; output.clear(); uint64_t relative=0;
 if(e.Animated()){if(level||frame>=e.frames)return false;relative=uint64_t(e.frames)*2+uint64_t(frame)*e.LevelBytes(0);}
 else {if(frame||level>=std::max(1u,unsigned(e.mipCount)))return false;for(unsigned i=0;i<level;++i)relative+=e.LevelBytes(i);}
 const auto bytes=e.LevelBytes(level);if(!bytes||relative+bytes>e.size||uint64_t(e.offset)+relative>UINT32_MAX||bytes>UINT32_MAX)return false;
 auto slice=e;slice.offset+=relative;slice.size=bytes;return ReadPayload(loc.path,slice,output);
}
// Read exactly the selected contiguous chain, never unselected mips or frames.
// A single backing allocation can be shared by all queued uploads.
inline bool ReadMipChain(const Located& loc,unsigned first,unsigned count,
                         std::vector<unsigned char>& output,std::vector<size_t>& offsets) {
 output.clear();offsets.clear();const auto& e=loc.entry;
 const unsigned total=e.Animated()?1:std::max(1u,unsigned(e.mipCount));
 if(!count||first>=total||count>total-first||total>16||!e.blockX||!e.blockY)return false;
 uint64_t relative=e.Animated()?uint64_t(e.frames)*2:0;
 if(e.Animated()&&!e.frames)return false;
 for(unsigned i=0;i<first;++i)relative+=e.LevelBytes(i);
 uint64_t bytes=0;std::vector<size_t> positions;positions.reserve(count);
 for(unsigned i=0;i<count;++i){const auto n=e.LevelBytes(first+i);if(!n||n>128ull*1024*1024-bytes)return false;positions.push_back(static_cast<size_t>(bytes));bytes+=n;}
 if(relative>e.size||bytes>e.size-relative||uint64_t(e.offset)+relative>UINT32_MAX||bytes>UINT32_MAX)return false;
 auto slice=e;slice.offset=static_cast<uint32_t>(uint64_t(e.offset)+relative);slice.size=static_cast<uint32_t>(bytes);
 if(!ReadPayload(loc.path,slice,output))return false;
 offsets=std::move(positions);return true;
}
inline bool ReadDelays(const Located& loc,std::vector<uint16_t>& delays) {
 delays.clear();if(!loc.entry.Animated())return false;auto slice=loc.entry;slice.size=uint32_t(slice.frames)*2;std::vector<unsigned char> data;if(!ReadPayload(loc.path,slice,data))return false;
 for(size_t i=0;i<data.size();i+=2)delays.push_back(U16(data.data()+i));return true;
}
// Bounded asynchronous page-cache read-ahead after a real archive access.
// Never touches RW/GL; no speculative texture allocation or unbounded backlog.
class ArchiveReadAhead {
public:
 void Hint(const Located& loc){uint64_t offset=uint64_t(loc.entry.offset)+loc.entry.size;if(offset>0x7fffffffull)return;
  offset&=~uint64_t(65535);ResourceReadAhead::Shared().Hint(loc.path,offset,64*1024,ResourceReadAhead::Texture);}
 unsigned Issued()const{auto s=ResourceReadAhead::Shared().Snapshot(ResourceReadAhead::Texture);return s.done+s.failed;}
 unsigned Accepted()const{return ResourceReadAhead::Shared().Snapshot(ResourceReadAhead::Texture).done;}
};

}
