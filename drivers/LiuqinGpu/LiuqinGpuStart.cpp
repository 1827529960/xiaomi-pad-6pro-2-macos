/* SPDX-License-Identifier: MIT */
#include "GpuUserClient.h"
#include "LiuqinGpuHandOver.h"
#include <IOKit/IOLib.h>
#include <kern/thread.h>
#include <mach/vm_param.h>

namespace {
enum : uint32_t {LookMs=250,LooksPerSecond=1000/LookMs,StuckLooks=10*LooksPerSecond,DescribeLooks=60*LooksPerSecond};
struct LiuqinGpu {
    LiuqinGpuBoard board;
    LiuqinGpuHandOver over;
    GpuDevice device;
    A830Call *retire;
    bool hang;
};
LiuqinGpu *gpu;                                        /* once it started */

void log(const char *line) {IOLog("LIUQIN GPU: %s\n",line);}
void retired(void *self,void *) {static_cast<LiuqinGpu *>(self)->device.retired();}
void lose(LiuqinGpu *g,const char *why)
{
    if(g->device.lost())return;
    log(why);
    g->board.stuck();
    g->device.lose();
}
/* Buffers and surfaces nothing uses give their pages back; page faults are put down to who made them; and a CP that gets nowhere ends every
 * program's waits. An endless shader stops everybody: the GPU's own hang detection does not see it. */
void watch(void *self,wait_result_t)
{
    auto *g=static_cast<LiuqinGpu *>(self);
    thread_set_thread_name(current_thread(),"liuqin-gpu-watch");
    uint64_t before=0;
    unsigned still=0;
    for(unsigned look=1;;++look) {
        IOSleep(LookMs);
        uint64_t address=0;
        if(g->board.fault(&address))g->device.faulted(address);
        if(look%LooksPerSecond==0)g->device.tick();
        const uint32_t fence=__atomic_load_n(g->board.fence,__ATOMIC_ACQUIRE);
        const uint64_t now=g->board.progress()*31+fence;
        still=fence==g->board.ring->lastSubmitted() || now!=before?0:still+1;
        before=now;
        if(__atomic_load_n(&g->hang,__ATOMIC_ACQUIRE))lose(g,"hang detected by the GPU");
        else if(still>=StuckLooks)lose(g,"a job got nowhere for 10 s");
        if(look%DescribeLooks==0) {
            static char text[4096];
            g->device.describe(text,sizeof text);
            for(char *line=text,*end;*line;line=end) {
                for(end=line;*end && *end!='\n';)++end;
                if(*end)*end++=0;
                log(line);
            }
        }
    }
}
/* What the GPU may hold wired: three quarters of the memory, and all but 2 GiB of it. */
uint64_t budget()
{
    const uint64_t most=max_mem/4*3,rest=max_mem>(UINT64_C(2)<<30)?max_mem-(UINT64_C(2)<<30):0;
    return (most<rest?most:rest)&~((UINT64_C(256)<<20)-1);
}
}

IOReturn LiuqinGpuStart(const LiuqinGpuBoard &board,IOService *accelerator,bool *back)
{
    *back=true;
    if(gpu)return kIOReturnBusy;
    auto *g=new LiuqinGpu{};
    if(!g)return kIOReturnNoMemory;
    g->board=board;
    if(!GpuCpuPagesFit() || !(g->retire=a830CallAllocate(retired,g)))return kIOReturnUnsupported;
    IOReturn status=g->over.prepare(board);
    board.note("GPU shared space filled",unsigned(status),g->over.space().rangeCount(),g->over.space().tableBytes());
    if(status)return status;                           /* what was made stays: nothing says that it is unused */

    GpuInfo info{};
    info.chip_id=board.chip_id;info.flags=GpuInfoCached;
    info.gmem_base=board.gmem_base;info.gmem_bytes=board.gmem_bytes;info.uche_trap_base=board.uche_trap_base;
    info.highest_bank_bit=board.highest_bank_bit;info.ubwc_swizzle=board.ubwc_swizzle;info.ubwc_version=board.ubwc_version;
    info.macrotile_mode=board.macrotile_mode;
    info.max_bo_bytes=GpuMemoryMaxBytes;info.budget_bytes=budget();
    GpuDeviceConfig config{};
    config.ring=board.ring;config.fence=board.fence;config.space=&g->over.space();config.info=info;config.output_bits=board.output_bits;
    /* The GPU stays on for as long as the system runs. */
    config.services.context=g;
    config.services.acquire=[](void *) -> IOReturn {return kIOReturnSuccess;};
    config.services.release=[](void *) {};
    config.services.awake=[](void *) {return true;};
    config.services.placed=[](void *) {};
    config.services.polled=[](void *) {return false;};
    config.services.ring_failed=[](void *self) {__atomic_store_n(&static_cast<LiuqinGpu *>(self)->hang,true,__ATOMIC_RELEASE);};
    config.services.log=log;

    GpuClockPair clocks{};
    if((status=g->over.take(&clocks,back)))return status;
    if(board.rehearsal) {*back=g->over.giveBack();return kIOReturnAborted;}
    *back=false;                                       /* the space has the GPU for good */
    if((status=GpuPublish(&g->device,config,accelerator)))return status;
    g->device.setClock(clocks.gpu,clocks.cpu);
    __atomic_store_n(&gpu,g,__ATOMIC_RELEASE);
    thread_t thread=THREAD_NULL;
    if(kernel_thread_start(watch,g,&thread)!=KERN_SUCCESS)return kIOReturnNoResources;
    thread_deallocate(thread);
    return kIOReturnSuccess;
}
bool LiuqinGpuStarted() {return __atomic_load_n(&gpu,__ATOMIC_ACQUIRE)!=nullptr;}
/* AGXAccelerator::newUserClient (patches/unixnu/0010-gpu-shared-space-client.patch). */
extern "C" bool liuqin_gpu_started(void) {return LiuqinGpuStarted();}
extern "C" IOReturn liuqin_gpu_new_user_client(IOService *provider,task_t task,void *security,UInt32 type,OSDictionary *properties,IOUserClient **handler)
{
    return GpuNewUserClient(provider,task,security,type,properties,handler);
}
void LiuqinGpuInterrupt(bool fence,bool hang)
{
    LiuqinGpu *g=__atomic_load_n(&gpu,__ATOMIC_ACQUIRE);
    if(hang)__atomic_store_n(&g->hang,true,__ATOMIC_RELEASE);
    if(!fence)return;
    g->device.completed();
    a830CallEnter(g->retire);
}
