// Native AudioToolbox AU host validation independent of headless registrar cache.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <string>
static std::string str(CFStringRef x){char b[512]{};if(!x||CFGetTypeID(x)!=CFStringGetTypeID()||!CFStringGetCString(x,b,sizeof(b),kCFStringEncodingUTF8))return {};return b;}
static CFStringRef get(CFDictionaryRef d,const char* key){auto k=CFStringCreateWithCString(nullptr,key,kCFStringEncodingUTF8);auto v=static_cast<CFStringRef>(CFDictionaryGetValue(d,k));CFRelease(k);return v;}
static OSType four(const std::string& s){if(s.size()!=4)return 0;return ((OSType)(unsigned char)s[0]<<24)|((OSType)(unsigned char)s[1]<<16)|((OSType)(unsigned char)s[2]<<8)|(OSType)(unsigned char)s[3];}
static bool check(OSStatus s,const char* what){if(s)std::cerr<<what<<": "<<s<<'\n';return s==noErr;}
int main(int argc,char** argv){
 if(argc!=4)return 1;const bool xl=std::strcmp(argv[3],"XL")==0;const char* path=argv[1];
 auto url=CFURLCreateFromFileSystemRepresentation(nullptr,(const UInt8*)path,std::strlen(path),true);if(!url)return 2;
 auto bundle=CFBundleCreate(nullptr,url);CFRelease(url);if(!bundle)return 3;
 auto info=CFBundleGetInfoDictionary(bundle);if(!info)return 4;auto components=static_cast<CFArrayRef>(CFDictionaryGetValue(info,CFSTR("AudioComponents")));if(!components||CFGetTypeID(components)!=CFArrayGetTypeID()||CFArrayGetCount(components)!=1)return 5;
 auto meta=static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(components,0));const auto type=str(get(meta,"type")),sub=str(get(meta,"subtype")),maker=str(get(meta,"manufacturer")),name=str(get(meta,"name"));auto factoryName=get(meta,"factoryFunction");
 if(type!="aumu"||sub!=argv[2]||maker!="Phnk"||name.find("Phunkshunz Audio:")!=0||!factoryName||str(get(info,"CFBundleShortVersionString"))!="1.12.1"){std::cerr<<type<<' '<<sub<<' '<<maker<<' '<<name<<'\n';return 6;}
 auto versionNumber=static_cast<CFNumberRef>(CFDictionaryGetValue(meta,CFSTR("version")));SInt32 version=0;if(!versionNumber||!CFNumberGetValue(versionNumber,kCFNumberSInt32Type,&version)||version!=0x010c01){std::cerr<<"Actual AU packed version 0x"<<std::hex<<version<<" expected 0x010c01\n";return 7;}
 if(!CFBundleLoadExecutable(bundle))return 8;auto factory=reinterpret_cast<AudioComponentFactoryFunction>(CFBundleGetFunctionPointerForName(bundle,factoryName));if(!factory)return 9;
 AudioComponentDescription desc{four(type),four(sub),four(maker),0,0};
 auto component=AudioComponentRegister(&desc,get(meta,"name"),(UInt32)version,factory);if(!component)return 10;
 AudioComponentInstance unit=nullptr;if(!check(AudioComponentInstanceNew(component,&unit),"AudioComponentInstanceNew")||!unit)return 11;
 UInt32 buses=0,size=sizeof(buses);if(!check(AudioUnitGetProperty(unit,kAudioUnitProperty_ElementCount,kAudioUnitScope_Output,0,&buses,&size),"Output element count")||buses!=(xl?17u:1u)){std::cerr<<"Output bus count "<<buses<<'\n';return 12;}
 AudioStreamBasicDescription fmt{};fmt.mSampleRate=48000;fmt.mFormatID=kAudioFormatLinearPCM;fmt.mFormatFlags=kAudioFormatFlagIsFloat|kAudioFormatFlagIsPacked|kAudioFormatFlagIsNonInterleaved;fmt.mBytesPerPacket=4;fmt.mFramesPerPacket=1;fmt.mBytesPerFrame=4;fmt.mChannelsPerFrame=2;fmt.mBitsPerChannel=32;
 for(UInt32 b=0;b<buses;++b)if(!check(AudioUnitSetProperty(unit,kAudioUnitProperty_StreamFormat,kAudioUnitScope_Output,b,&fmt,sizeof(fmt)),"Enable stereo output format"))return 13;
 UInt32 maxFrames=512;if(!check(AudioUnitSetProperty(unit,kAudioUnitProperty_MaximumFramesPerSlice,kAudioUnitScope_Global,0,&maxFrames,sizeof(maxFrames)),"Max frames"))return 14;
 if(!check(AudioUnitInitialize(unit),"Initialize"))return 15;
 if(!check(MusicDeviceMIDIEvent(unit,0x90,36,108,0),"MIDI note"))return 16;
 struct StereoList{UInt32 mNumberBuffers;AudioBuffer mBuffers[2];};std::array<float,64> l{},r{};float peak=0;
 for(int block=0;block<16;++block){AudioTimeStamp ts{};ts.mSampleTime=block*64;ts.mFlags=kAudioTimeStampSampleTimeValid;for(UInt32 bus=0;bus<buses;++bus){l.fill(0);r.fill(0);StereoList out{2,{{1,(UInt32)sizeof(l),l.data()},{1,(UInt32)sizeof(r),r.data()}}};AudioUnitRenderActionFlags flags=0;if(!check(AudioUnitRender(unit,&flags,&ts,bus,64,reinterpret_cast<AudioBufferList*>(&out)),"Render AU"))return 17;for(float x:l){if(!std::isfinite(x))return 18;peak=std::max(peak,std::abs(x));}for(float x:r){if(!std::isfinite(x))return 18;peak=std::max(peak,std::abs(x));}}}
 if(xl?peak>1e-8f:peak<1e-5f){std::cerr<<"Unexpected licence/audio peak "<<peak<<'\n';return 19;}
 AudioUnitUninitialize(unit);AudioComponentInstanceDispose(unit);
 std::cout<<"Native AU "<<name<<" "<<type<<'/'<<sub<<'/'<<maker<<", version 1.12.1, "<<buses<<" stereo outputs, "<<(xl?"locked silence":"audible free MIDI note")<<", direct factory validated.\n";
 return 0;
}
