#pragma once
#include <cstdint>
#include <cstdio>
namespace arm916 {
enum Stop { Finished, Limit, Changed, Unaligned, Bank, Mapping, Debug, Guard, Stops };
struct Metrics {
    uint64_t ends[Stops]{},ops=0,reads=0,busy=0,repeat=0,jumps=0;
    uint64_t timed=0,timedOps=0,enter=0,body=0,leave=0;
    uint64_t attempts()const{uint64_t n=0;for(auto a:ends)n+=a;return n;}
    void add(const Metrics& q){
        for(unsigned i=0;i<Stops;++i)ends[i]+=q.ends[i];
        ops+=q.ops;reads+=q.reads;busy+=q.busy;repeat+=q.repeat;jumps+=q.jumps;
        timed+=q.timed;timedOps+=q.timedOps;enter+=q.enter;body+=q.body;leave+=q.leave;
    }
    void report(FILE* f,uint64_t frame,const char* band,unsigned id)const{
        if(!attempts()&&!reads&&!repeat)return;
        auto u=[](uint64_t x){return (unsigned long long)x;};
        const char* ids[]={"think","setup","transfer"};
        std::fprintf(f,"[seq916] end_frame=%llu band=%s path=%s attempts=%llu complete=%llu ops=%llu limit=%llu changed=%llu unaligned=%llu bank=%llu mapping=%llu debug=%llu guard=%llu jumps=%llu status_reads=%llu busy=%llu retries=%llu timed=%llu timed_ops=%llu enter_ns_sum=%llu body_ns_sum=%llu exit_ns_sum=%llu\n",
           u(frame),band,ids[id],u(attempts()),u(ends[Finished]),u(ops),u(ends[Limit]),u(ends[Changed]),
           u(ends[Unaligned]),u(ends[Bank]),u(ends[Mapping]),u(ends[Debug]),u(ends[Guard]),u(jumps),
           u(reads),u(busy),u(repeat),u(timed),u(timedOps),u(enter),u(body),u(leave));
    }
};
inline Metrics current[3]{};
inline unsigned serial[3]{};
}
