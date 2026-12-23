#pragma once
// V108.39: advisory, bounded asynchronous I/O. Workers own copied paths/ranges,
// never game pointers, engine file handles, RW resources, or GL contexts.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <cerrno>
namespace ResourceReadAhead {
enum Kind : unsigned { Model, Texture, Count };
struct Stats { uint64_t queued{}, done{}, failed{}, bytes{}, duplicate{}, dropped{}; };
class Pool {
    using Clock=std::chrono::steady_clock;
    struct Job {std::string path;uint64_t offset{};size_t bytes{};Kind kind{};bool urgent{};};
    struct Recent {Job job;Clock::time_point at;};
    struct Counters {std::atomic<uint64_t> queued{0},done{0},failed{0},bytes{0},duplicate{0},dropped{0};};
    static constexpr size_t MaxQueue=24, MaxRead=512*1024, MaxRecent=64;
    std::mutex m;std::condition_variable cv;std::deque<Job> queue;std::vector<Job> active;std::deque<Recent> recent;
    std::array<Counters,Count> counters;bool stopping=false;std::vector<std::thread> threads;
    static bool Covers(const Job& a,const Job& b){return a.path==b.path&&a.offset<=b.offset&&b.offset-a.offset<=a.bytes&&b.bytes<=a.bytes-(b.offset-a.offset);}
    static size_t Read(const Job& j){
        int fd=open(j.path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);if(fd<0)return 0;
        struct stat st{};size_t total=0;
        if(fstat(fd,&st)==0&&S_ISREG(st.st_mode)&&st.st_size>0&&j.offset<static_cast<uint64_t>(st.st_size)){
            const size_t limit=static_cast<size_t>(std::min<uint64_t>(j.bytes,static_cast<uint64_t>(st.st_size)-j.offset));
            std::array<unsigned char,64*1024> scratch{};
            while(total<limit){const auto n=pread(fd,scratch.data(),std::min(scratch.size(),limit-total),static_cast<off_t>(j.offset+total));if(n<0&&errno==EINTR)continue;if(n<=0)break;total+=static_cast<size_t>(n);}
        }
        close(fd);return total;
    }
    void Run(){
        setpriority(PRIO_PROCESS,0,10);
        for(;;){Job j;{std::unique_lock<std::mutex> l(m);cv.wait(l,[&]{return stopping||!queue.empty();});if(stopping)return;
            auto it=std::find_if(queue.begin(),queue.end(),[](const Job& x){return x.urgent;});if(it==queue.end())it=queue.begin();
            j=std::move(*it);queue.erase(it);active.push_back(j);}
            const auto n=Read(j);auto& c=counters[j.kind];c.bytes+=n;if(n==j.bytes)++c.done;else ++c.failed;
            {std::lock_guard<std::mutex> l(m);auto it=std::find_if(active.begin(),active.end(),[&](const Job& x){return x.kind==j.kind&&x.offset==j.offset&&x.bytes==j.bytes&&x.path==j.path;});if(it!=active.end())active.erase(it);
             if(n){j.bytes=n;recent.push_back({std::move(j),Clock::now()});if(recent.size()>MaxRecent)recent.pop_front();}}
        }
    }
public:
    explicit Pool(unsigned count=(std::thread::hardware_concurrency()>=4?2:1)){
        count=std::max(1u,std::min(2u,count));threads.reserve(count);active.reserve(count);
        for(unsigned i=0;i<count;++i){try{threads.emplace_back([this]{Run();});}catch(...){break;}}
    }
    ~Pool(){{std::lock_guard<std::mutex> l(m);stopping=true;queue.clear();}cv.notify_all();for(auto& t:threads)if(t.joinable())t.join();}
    Pool(const Pool&)=delete;Pool& operator=(const Pool&)=delete;
    unsigned Workers()const{return threads.size();}
    bool Hint(const std::string& path,uint64_t offset,uint64_t bytes,Kind kind,bool urgent=false){
        if(path.empty()||!bytes||offset>=0x7fffffffull||kind>=Count||threads.empty())return false;
        bytes=std::min<uint64_t>(bytes,MaxRead);bytes=std::min<uint64_t>(bytes,0x7fffffffull-offset);
        Job j{path,offset,static_cast<size_t>(bytes),kind,urgent};auto& c=counters[kind];
        std::lock_guard<std::mutex> l(m);if(stopping)return false;
        for(auto& q:queue)if(Covers(q,j)){if(urgent)q.urgent=true;++c.duplicate;return false;}
        for(auto& q:active)if(Covers(q,j)){++c.duplicate;return false;}
        const auto now=Clock::now();while(!recent.empty()&&now-recent.front().at>std::chrono::seconds(2))recent.pop_front();
        for(auto& r:recent)if(Covers(r.job,j)){++c.duplicate;return false;}
        if(queue.size()>=MaxQueue){auto victim=std::find_if(queue.rbegin(),queue.rend(),[](const Job& x){return !x.urgent;});if(!urgent||victim==queue.rend()){++c.dropped;return false;}++counters[victim->kind].dropped;queue.erase(std::next(victim).base());}
        queue.push_back(std::move(j));++c.queued;cv.notify_one();return true;
    }
    Stats Snapshot(Kind k)const{const auto& c=counters[k];return {c.queued.load(),c.done.load(),c.failed.load(),c.bytes.load(),c.duplicate.load(),c.dropped.load()};}
};
inline Pool& Shared(){static Pool pool;return pool;}
}
