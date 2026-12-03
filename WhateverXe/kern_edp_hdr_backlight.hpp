// Intel eDP HDR/OLED "nits" brightness over AUX (Intel TCON DPCD 0x340-0x357).
// Register meanings follow Linux i915 intel_dp_aux_backlight.c (INTEL_EDP_HDR_*);
// independent implementation. Used only when the panel has no usable VESA AUX
// brightness (e.g. Samsung eDP 1.4 OLEDs that report DPCD 0x724 = 0) but advertises
// Intel SDR brightness over AUX in nits. Nothing outside 0x344 and 0x354-0x357 is written.
#ifndef KERN_EDP_HDR_BACKLIGHT_HPP
#define KERN_EDP_HDR_BACKLIGHT_HPP
#include <stdint.h>
namespace EDPHDRBacklight {
constexpr uint32_t TconCap0=0x340;        // version
constexpr uint8_t  NitsCap=1U<<4;          // CAP1: brightness in nits
constexpr uint8_t  SdrAuxCap=1U<<0;        // CAP2: SDR brightness over AUX
constexpr uint32_t Ctrl=0x344;             // GETSET_CTRL_PARAMS
constexpr uint8_t  AuxEnable=1U<<4;        // TCON_BRIGHTNESS_AUX_ENABLE
constexpr uint8_t  SdpOverrideAux=1U<<7;   // TCON_SDP_OVERRIDE_AUX
constexpr uint32_t NitsLsb=0x354;          // nits LSB, MSB, then 2 bytes delta frames
// i915 uses the VBT's max luminance; this machine reports 400 (intel_backlight max_brightness).
constexpr uint32_t MaxNits=400;
constexpr uint32_t MinNits=5;              // keep the panel visibly lit at the lowest slider step
constexpr uint32_t EnableDefaultNits=200;  // first enable before macOS has sent a level
struct Caps {bool valid {};};
template<class IO> bool probe(IO &io,Caps &c) {
 // The Intel TCON interface belongs to eDP 1.4+ panels (DPCD 0x700 >= 4); older panels keep
 // the VESA/PWM paths untouched and are never asked for the Intel registers.
 uint8_t rev=0,cap[4] {};
 if(!io.read(0x700,&rev,1) || rev<4)return false;
 if(!io.read(TconCap0,cap,4) || !cap[0])return false;
 c.valid=(cap[1]&NitsCap) && (cap[2]&SdrAuxCap);
 return c.valid;
}
inline uint32_t nitsFor(uint32_t brightness,bool enabling) {
 if(enabling && !brightness)return EnableDefaultNits;
 uint32_t n=uint32_t((uint64_t(brightness)*MaxNits+32767)/65535);
 return n<MinNits?MinNits:n>MaxNits?MaxNits:n;
}
template<class IO> bool level(IO &io,uint32_t nits) {
 uint8_t data[4]={uint8_t(nits&0xFF),uint8_t((nits>>8)&0xFF),0,0},check[2] {};
 return io.write(NitsLsb,data,4) && io.read(NitsLsb,check,2) && check[0]==data[0] && check[1]==data[1];
}
// action: 0 level, 1 enable, 2 disable (EDPAuxBacklight::Action order).
template<class IO> bool apply(IO &io,const Caps &c,unsigned action,uint32_t brightness) {
 if(!c.valid || brightness>65535)return false;
 if(action==2)return true; // like i915: AUX brightness has no disable step; panel power-off follows
 uint8_t ctrl=0;if(!io.read(Ctrl,&ctrl,1))return false;
 uint8_t want=uint8_t(ctrl|AuxEnable|SdpOverrideAux);
 if(want!=ctrl) {
  if(!io.write(Ctrl,&want,1))return false;
  uint8_t after=0;if(!io.read(Ctrl,&after,1) || (after&(AuxEnable|SdpOverrideAux))!=(AuxEnable|SdpOverrideAux))return false;
 }
 return level(io,nitsFor(brightness,action==1));
}
}
#endif
