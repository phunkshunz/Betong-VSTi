#include <clap/clap.h>
#include <algorithm>
#include <array>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif
static const void* CLAP_ABI ext(const clap_host_t*,const char*){return nullptr;}
static void CLAP_ABI request(const clap_host_t*){}
int main(int argc,char** argv){
 if(argc!=4)return 1;auto path=std::filesystem::absolute(argv[1]);const bool xl=std::strcmp(argv[3],"XL")==0;
#ifdef _WIN32
 auto lib=LoadLibraryW(path.c_str());auto* entry=lib?reinterpret_cast<const clap_plugin_entry_t*>(GetProcAddress(lib,"clap_entry")):nullptr;
#else
 auto lib=dlopen(path.c_str(),RTLD_NOW|RTLD_LOCAL);if(!lib)std::fprintf(stderr,"%s\n",dlerror());auto* entry=lib?static_cast<const clap_plugin_entry_t*>(dlsym(lib,"clap_entry")):nullptr;
#endif
 auto pluginPath=path;
#ifdef __APPLE__
 pluginPath=path.parent_path().parent_path().parent_path();
#endif
 auto pathText=pluginPath.u8string();if(!entry||!clap_version_is_compatible(entry->clap_version)||!entry->init(pathText.c_str()))return 2;
 auto* f=static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));if(!f||f->get_plugin_count(f)!=1)return 3;
 auto* d=f->get_plugin_descriptor(f,0);if(!d||std::strcmp(d->id,argv[2])||std::strcmp(d->vendor,"Phunkshunz Audio")||std::strcmp(d->version,xl?"1.13.2":"1.13.1"))return 4;
 clap_host_t host{CLAP_VERSION,nullptr,"BETONG native format smoke","Phunkshunz Audio","https://phunkshunzaudio.se","1",ext,request,request,request};
 auto* p=f->create_plugin(f,&host,d->id);if(!p||!p->init(p))return 5;
 auto* ports=static_cast<const clap_plugin_audio_ports_t*>(p->get_extension(p,CLAP_EXT_AUDIO_PORTS));const unsigned count=xl?17:1;if(!ports||ports->count(p,true)!=0||ports->count(p,false)!=count)return 6;
 for(unsigned i=0;i<count;++i){clap_audio_port_info_t info{};if(!ports->get(p,i,false,&info)||info.channel_count!=2)return 7;std::printf("Audio port %u: %s (%u channels)\n",i,info.name,info.channel_count);}
 if(!p->activate(p,48000,64,64)||!p->start_processing(p))return 8;
 std::array<std::array<float,64>,34> audio{};std::array<std::array<float*,2>,17> pointers{};std::array<clap_audio_buffer_t,17> buffers{};
 for(unsigned i=0;i<count;++i){pointers[i]={audio[2*i].data(),audio[2*i+1].data()};buffers[i].data32=pointers[i].data();buffers[i].channel_count=2;}
 clap_event_midi_t note{};note.header.size=sizeof(note);note.header.space_id=CLAP_CORE_EVENT_SPACE_ID;note.header.type=CLAP_EVENT_MIDI;note.header.time=0;note.port_index=0;note.data[0]=0x90;note.data[1]=36;note.data[2]=108;
 clap_input_events_t in{&note,[](const clap_input_events_t* e)->uint32_t{return e->ctx?1:0;},[](const clap_input_events_t*e,uint32_t)->const clap_event_header_t*{return e->ctx?&static_cast<clap_event_midi_t*>(e->ctx)->header:nullptr;}};
 clap_output_events_t out{nullptr,[](const clap_output_events_t*,const clap_event_header_t*){return true;}};clap_process_t proc{};proc.frames_count=64;proc.audio_outputs=buffers.data();proc.audio_outputs_count=count;proc.in_events=&in;proc.out_events=&out;float peak=0;
 for(int block=0;block<16;++block){if(p->process(p,&proc)==CLAP_PROCESS_ERROR)return 9;in.ctx=nullptr;for(unsigned c=0;c<count*2;++c)for(float x:audio[c]){if(!std::isfinite(x))return 10;peak=std::max(peak,std::abs(x));}}
 if((xl&&peak>1e-8f)||(!xl&&peak<.00001f))return 11;
 p->stop_processing(p);p->deactivate(p);p->destroy(p);entry->deinit();
#ifdef _WIN32
 FreeLibrary(lib);
#else
 dlclose(lib);
#endif
 std::printf("%s CLAP actual host identity/version, %u stereo outputs, %s licence behavior validated.\n",xl?"XL":"FREE",count,xl?"locked silence":"audible free MIDI note");
}
