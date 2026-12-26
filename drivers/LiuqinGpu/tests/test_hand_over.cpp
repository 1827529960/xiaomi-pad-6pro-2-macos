/* SPDX-License-Identifier: MIT */
/* The bank's change from the bring-up's table to the core's space, and the way back. */
#include "GpuRig.h"
#include "LiuqinGpuHandOver.h"

static Rig *rig;
static bool stuck;
static std::mutex turn;                                /* the CP takes one step at a time, whoever watches it */
static uint32_t latched;                               /* a fault that the bring-up left in the bank */

struct Machine {
    enum : uint64_t {First=UINT64_C(2)<<48|0x812345000,MicrocodeIova=0x100000,PowerUpIova=0x301000,ScratchIova=0x302000,GmemBase=0x1000000,
        GmemBytes=0x200000};
    Rig r{Rig::BringUp{First}};
    GpuMemory microcode,power_up,scratch;
    LiuqinGpuHandOver over;
    LiuqinGpuBoard board{};
    static LiuqinGpuBuffer at(const GpuMemory &memory,uint64_t bytes,uint64_t iova) {return {memory.spans()[0].physical,bytes,iova};}
    Machine()
    {
        rig=&r;stuck=false;latched=0;
        CHECK(!microcode.allocate(5*Page,40,true) && !power_up.allocate(Page,40,true) && !scratch.allocate(Page,40,true));
        LiuqinGpuBuffer fences=r.fences();
        fences.bytes=Granule;                          /* the bring-up's records are 4 KiB each, one after another */
        board.ring=&r.ring;board.smmu=r.smmu();board.context_offset=Rig::ContextOffset;board.input_bits=48;board.output_bits=40;
        board.microcode=at(microcode,0x13000,MicrocodeIova);board.ring_memory=r.ringMemory();board.fences=fences;
        board.power_up=at(power_up,Granule,PowerUpIova);board.scratch=at(scratch,Granule,ScratchIova);
        board.fence=r.fence();
        board.clock_slot=reinterpret_cast<volatile uint64_t *>(static_cast<uint8_t *>(scratch.mapping())+Granule-8);
        board.clock_iova=ScratchIova+uint64_t(Granule)-8;
        board.gmem_base=GmemBase;board.gmem_bytes=GmemBytes;
        board.wait=[](uint32_t fence) {
            const std::lock_guard held(turn);
            while(!stuck && rig->step()) {}
            return int32_t(*rig->fence()-fence)>=0;
        };
        board.fault=[](uint64_t *address) {
            const uint32_t fault=latched?std::exchange(latched,0):rig->faults.empty()?0:0x402;
            if(!rig->faults.empty()) {*address=rig->faults.back();rig->faults.clear();}
            return fault;
        };
        board.cut=[](void *) {++rig->cut_off;return kIOReturnSuccess;};
        board.note=[](const char *,unsigned,uint64_t,uint64_t) {};
    }
};
/* The clocks are asked for with a submission nobody waits for but by its slot: the CP is another processor. */
struct Processor {
    std::atomic<bool> stop{false};
    std::thread thread;
    explicit Processor(Machine &m):thread([this,&m] {
        while(!stop) {
            const std::lock_guard held(turn);
            if(*m.board.clock_slot==0 && m.r.ran.size())m.r.step();
        }
    }) {}
    ~Processor() {stop=true;thread.join();}
};

static void handedOver()
{
    Machine m;
    latched=0x402;                                     /* not a fault of the new space's */
    CHECK(!m.over.prepare(m.board));
    CHECK(m.r.ttbr0==Machine::First);                  /* no register so far */
    GpuClockPair clocks{};
    bool back=true;
    m.r.cp_ahead=777;
    {
        Processor cp(m);
        CHECK(!m.over.take(&clocks,&back));
    }
    CHECK((m.r.ttbr0>>48)==3 && m.r.ttbr0!=Machine::First && back);
    const uint64_t expect=m.r.counter(clocks.cpu);
    CHECK(clocks.gpu && (clocks.gpu>expect?clocks.gpu-expect:expect-clocks.gpu)<20*19200);
    /* What the CP had is where it was, in the pages it was in. */
    const auto same=[&](const LiuqinGpuBuffer &b,bool written) {
        for(uint64_t at=0;at<b.bytes;at+=Granule)CHECK(m.r.reach(b.iova+at,written)==b.physical+at);
    };
    same(m.board.microcode,false);same(m.board.ring_memory,false);same(m.board.fences,true);same(m.board.power_up,true);
    same(m.board.scratch,true);
    /* A command buffer's accesses are unprivileged (descriptor bit 6 lets them in): not to what the CP goes by. */
    for(const LiuqinGpuBuffer &b:{m.board.ring_memory,m.board.fences,m.board.power_up,m.board.scratch})
        CHECK(!(m.r.descriptor(b.iova)&1u<<6));
    CHECK(m.r.descriptor(Machine::MicrocodeIova)&1u<<6);
    CHECK(!m.r.reach(m.board.scratch.iova+Granule) && !m.r.reach(Machine::MicrocodeIova+0x13000));
    /* Zeros at address 0, nothing at the GMEM window, and the test's pages are gone. */
    for(uint64_t at=0;at<0x10000;at+=Granule) {const uint8_t *zero=m.r.cpu(at);CHECK(zero && !zero[0] && !zero[Granule-1]);}
    CHECK(!m.r.reach(0x10000) && !m.r.reach(Machine::GmemBase) && !m.r.reach(GpuPoolStart));
    GpuRange taken;
    CHECK(m.over.space().reserveAt(&taken,Machine::GmemBase,Granule)==kIOReturnBusy);
    CHECK(!m.over.space().reserve(&taken,Page) && taken.iova==GpuPoolStart);
    CHECK(!m.r.cut_off);
    /* A rehearsal ends with the first table, and the CP still runs. */
    CHECK(m.over.giveBack() && m.r.ttbr0==Machine::First);
}

/* A job in the new space faults, but the CP goes on: the bring-up's table again. */
static void takenBack()
{
    Machine m;
    CHECK(!m.over.prepare(m.board));
    m.board.fault=[](uint64_t *address) {
        static int asked;
        *address=0x1234;
        return asked++?0x402u:0u;
    };
    LiuqinGpuHandOver over;
    CHECK(!over.prepare(m.board));
    GpuClockPair clocks{};
    bool back=false;
    {
        Processor cp(m);
        CHECK(over.take(&clocks,&back)==kIOReturnIOError);
    }
    CHECK(back && m.r.ttbr0==Machine::First);
}

/* The CP does not come back from the first job: nothing may be offered on that GPU, on either table. */
static void lost()
{
    Machine m;
    CHECK(!m.over.prepare(m.board));
    stuck=true;
    GpuClockPair clocks{};
    bool back=true;
    CHECK(m.over.take(&clocks,&back)==kIOReturnTimeout && !back);
}

/* Memory that does not fit is refused before the bank changes. */
static void refused()
{
    Machine m;
    m.board.scratch.iova=m.board.power_up.iova;
    CHECK(m.over.prepare(m.board)==kIOReturnBusy);
    Machine high;
    high.board.scratch.physical=UINT64_C(1)<<40;
    CHECK(high.over.prepare(high.board)==kIOReturnBadArgument);
    CHECK(high.r.ttbr0==Machine::First);
}

int main()
{
    handedOver();takenBack();lost();refused();
    std::printf("gpu hand-over: %s\n",failures?"FAILED":"ok");
    return failures!=0;
}
