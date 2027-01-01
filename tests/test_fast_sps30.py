"""Run the actual ESPHome SPS30 code with deterministic register replies."""
from pathlib import Path
import tempfile,subprocess
import unittest
HERE=Path(__file__).resolve().parent
class FastSps30(unittest.TestCase):
 def test_diagnostic(self):
  with tempfile.TemporaryDirectory() as tmp:
   d=Path(tmp)
   src=HERE.parent/'components'/'sps30'
   for f in ('core/component.h','core/hal.h','core/log.h','components/sensor/sensor.h','components/sensirion_common/i2c_sensirion.h'):
    p=d/'esphome'/f;p.parent.mkdir(parents=True,exist_ok=True);p.touch()
   host=d/'host.cpp'
   host.write_text(r"""
#include <cassert>
#include <optional>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <functional>
#include <limits>
#include <algorithm>
using std::optional;
#define ESPHOME_LOG_TAG(...)
#define ESP_LOGV(...)
#define ESP_LOGE(...)
#define ESP_LOGD(...)
#define ESP_LOGW(...)
#define ESP_LOGCONFIG(...)
#define LOG_I2C_DEVICE(...)
#define LOG_UPDATE_INTERVAL(...)
#define LOG_SENSOR(...)
#define LOG_STR(x) x
#define SUB_SENSOR(...)
#define PUBLISH_STATE(x,y) published++
uint32_t clock_ms=0;
uint32_t millis(){return clock_ms;}
int published=0, starts=0, regs=0, status_reads=0;
bool failed=false,warning=false,bad_start=false;
std::function<void()> pending;
struct PollingComponent {
 virtual void setup(){} virtual void update(){} virtual void dump_config(){}
 bool is_failed(){return failed;} bool status_has_warning(){return warning;}
 void status_set_warning(){warning=true;} void status_clear_warning(){warning=false;}
 bool status_comm_check(bool v){return v;} bool setup_check(bool success,const char*){return success;}
 template<typename F> void set_timeout(int delay,F f){if(delay==50)pending=f;else f();}
};
uint16_t ver=0x202,badreg=0,ready=1;
uint32_t flags=0;
float sample[10]={1,2,3,4,0,0,0,0,0,0.5};
namespace esphome::sensirion_common {
struct SensirionI2CDevice {
 bool get_register(uint16_t cmd,uint16_t &out,int delay){return get_register(cmd,&out,1,delay);}
 bool get_register(uint16_t cmd,uint16_t *out,int n,int delay){
   ++regs;
   if(cmd==badreg)return false; // includes a CRC rejected by SensirionI2CDevice
   switch(cmd){
    case 0xd100:*out=ver;break;
    case 0xd033:std::fill_n(out,n,0x4141);break;
    case 0x202:*out=ready;break;
    case 0x300:assert(n==20); for(int i=0;i<10;i++){
     uint32_t v;std::memcpy(&v,sample+i,4);out[2*i]=v>>16;out[2*i+1]=v;
    }break;
    case 0xd206:assert(n==2);++status_reads;out[0]=flags>>16;out[1]=flags;break;
    default:assert(false);
   }return true;
 }
 bool read_data(uint16_t* out,int n){std::fill_n(out,n,0);if(n==1)*out=1;return true;}
 bool write_command(uint16_t cmd,uint32_t=0){if(cmd==0x10){++starts;return !bad_start;}return true;}
};}
#include "sps30.cpp"
using PM=esphome::sps30::SPS30Component;
int step(PM &p,unsigned now){clock_ms=now;return p.quick_test_step();}
int main(){
 PM p;
 p.quick_test_begin();
 assert(step(p,0)==0 && regs==0);
 p.setup();
 assert(p.quick_test_known() && p.quick_test_measuring() && starts==1);
 assert(step(p,500)==0 && p.quick_test_samples()==0); // discard old
 assert(step(p,1500)==0 && p.quick_test_samples()==1);
 assert(step(p,1600)==0 && p.quick_test_samples()==1);
 assert(step(p,7400)==0 && p.quick_test_samples()==2);
 assert(step(p,8450)==1 && p.quick_test_has_status() && p.quick_test_pm25()==2);
 assert(!published);
 clock_ms=10000;p.start_measurement();assert(starts==1);
 p.update();assert(!pending && published==0);
 auto rerun=[&](){p.quick_test_begin();assert(step(p,11000)==0 && !p.quick_test_samples());assert(step(p,12000)==0);return step(p,13000);};
 for(auto b:{4,5}){flags=1u<<b;assert(rerun()==-1);}
 flags=1u<<21;assert(rerun()==0);flags=0;assert(step(p,14000)==1);
 flags=1u<<31;assert(rerun()==1);flags=0;
 for(auto r:{0xd206,0x0300,0x0202}) {p.quick_test_begin();badreg=r;int rc=step(p,18000);if(r==0xd206){assert(rc==0);assert(step(p,19000)==0);rc=step(p,20000);}assert(rc==-1);badreg=0;}
 ready=0;p.quick_test_begin();for(int i=0;i<180;i++)assert(step(p,20000+i*250)==0);
 ready=2;assert(step(p,66000)==-1);ready=1;
 for(auto f:{-1.f,5.f,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()}){
  sample[1]=f;p.quick_test_begin();assert(step(p,70000)==0);assert(step(p,71000)==-1);
 }
 std::fill_n(sample,10,0.f);assert(rerun()==1 && p.quick_test_pm25()==0);
 p.quick_test_begin();warning=true;assert(step(p,15000)==-1);warning=false;
 failed=true;assert(step(p,15500)==-1);failed=false;
 assert(!published);
 p.quick_test_begin();clock_ms=30100;p.update();assert(pending);int last=regs;
 assert(step(p,30101)==0 && regs==last);pending();assert(published==10);
 p.stop_measurement();p.quick_test_begin();assert(step(p,31000)==0 && !p.quick_test_measuring() && regs==last);
 p.start_measurement();assert(starts==2);assert(step(p,31500)==0);assert(step(p,32600)==0);assert(step(p,34000)==0);
 assert(step(p,39500)==1);
 ver=0x201;int old=status_reads;clock_ms=0;PM old_dev;old_dev.setup();old_dev.quick_test_begin();
 assert(step(old_dev,300)==0 && step(old_dev,2000)==0 && step(old_dev,8050)==1);
 assert(!old_dev.quick_test_has_status()&&status_reads==old);
 PM start_failure;bad_start=true;start_failure.setup();assert(step(start_failure,1000)==-1);
 bad_start=false;clock_ms=UINT32_MAX-4000;PM wrap;wrap.setup();wrap.quick_test_begin();
 assert(step(wrap,UINT32_MAX-3000)==0 && step(wrap,UINT32_MAX-1000)==0 && step(wrap,4500)==1);
 puts("SPS30 OK: warmup, stale, ready, CRC-return, PM values, fan/laser/status, quiet, reset, old firmware, wrap, scheduler, no early publication");
}
""")
   exe=d/'test'
   subprocess.run(['c++','-std=c++17','-O1','-fsanitize=undefined','-fno-sanitize-recover=all','-I',str(src),'-I',str(d),str(host),'-o',str(exe)],check=True)
   subprocess.run([str(exe)],check=True)
if __name__=='__main__':unittest.main()
