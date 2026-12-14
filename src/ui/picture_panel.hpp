// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../demo_renderer.hpp"
#include "../account_file.hpp"
#include "../settings_file.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
namespace opennow::picture {
struct Grade {
    int brightness=0,contrast=100,saturation=100,gamma=100,warmth=0,sharpness=0;
    bool operator==(const Grade&) const=default;
};
inline constexpr const char* names[]={"Original","Cinematic","Bright","OLED","Sharpen","Vivid","Custom"};
inline constexpr Grade presets[]={{},{-3,110,90,105,7,0},{8,100,105,115,0,0},{-3,115,110,95,0,0},{0,100,100,100,0,30},{2,110,130,105,0,12}};
struct Panel {
    Grade grade{};
    int profile=0,row=0;
    unsigned flags=31; // master, ping, bitrate, fps, loss; master initially off below
    bool open=false;
    Panel(){flags=30;}
    void adjust(int delta) {
        if(row==0){profile=(profile+delta+7)%7;if(profile<6)grade=presets[profile];return;}
        if(row>=7){flags^=1u<<(row-7);return;}
        int* values[]={&grade.brightness,&grade.contrast,&grade.saturation,&grade.gamma,&grade.warmth,&grade.sharpness};
        constexpr int low[]={-20,60,0,60,-30,0},high[]={20,150,160,150,30,50};
        const int i=row-1;*values[i]=std::clamp(*values[i]+delta*(i==5?5:2),low[i],high[i]);profile=6;
    }
    bool hud()const{return (flags&1)!=0;}
};
inline void load(Panel& p,const char* path) {
    unsigned char b[40]{};const int fd=accountFile::open(path,O_RDONLY|O_NOFOLLOW);if(fd<0)return;
    const auto n=accountFile::read(fd,b,sizeof(b));accountFile::close(fd);
    if(n!=sizeof(b)||std::memcmp(b,"ONP1",4)||settingsFile::read32(b+36)!=settingsFile::checksum(b,36))return;
    const auto v=[&](unsigned i){return settingsFile::read32(b+i);};
    if(v(4)>6||v(8)>31||v(12)>40||v(16)<60||v(16)>150||v(20)>160||v(24)<60||v(24)>150||v(28)>60||v(32)>50)return;
    p.profile=int(v(4));p.flags=v(8);p.grade={int(v(12))-20,int(v(16)),int(v(20)),int(v(24)),int(v(28))-30,int(v(32))};
}
inline bool save(const Panel& p,const char* path) {
    unsigned char b[40]{};std::memcpy(b,"ONP1",4);
    const unsigned values[]={unsigned(p.profile),p.flags,unsigned(p.grade.brightness+20),unsigned(p.grade.contrast),unsigned(p.grade.saturation),unsigned(p.grade.gamma),unsigned(p.grade.warmth+30),unsigned(p.grade.sharpness)};
    for(unsigned i=0;i<8;++i)settingsFile::write32(b+4+i*4,values[i]);
    settingsFile::write32(b+36,settingsFile::checksum(b,36));
    char tmp[1024];if(std::snprintf(tmp,sizeof(tmp),"%s.tmp",path)>=int(sizeof(tmp)))return false;
    const int fd=accountFile::open(tmp,O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW,0600);if(fd<0)return false;
    bool ok=accountFile::write(fd,b,sizeof(b))==sizeof(b);if(ok)ok=accountFile::sync(fd)==0;
    ok=accountFile::close(fd)==0&&ok;if(ok)ok=accountFile::rename(tmp,path)==0;
    if(!ok)accountFile::remove(tmp);return ok;
}
struct Metrics { double ping=-1,bitrate=-1,fps=-1;long long lost=-1; };
inline void draw(ps5::demo::Canvas& c,const Panel& p,const Metrics& m,bool supported) {
    using C=ps5::demo::Color;
    constexpr auto white=C::white,gray=static_cast<C>(0xffbbbbbb),green=static_cast<C>(0xff9ce96c),bg=static_cast<C>(0xff171717),focus=static_cast<C>(0xff383838);
    char buf[96];
    if(p.hud()&&(p.flags&30)){
        unsigned rows=0;for(unsigned bit=2;bit<=16;bit*=2)if(p.flags&bit)++rows;
        c.roundRect(24,24,350,34+rows*30,12,bg);
        unsigned y=36;
        const auto line=[&](const char* label,double v,const char* unit){if(v<0)std::snprintf(buf,sizeof(buf),"%s: --",label);else std::snprintf(buf,sizeof(buf),"%s: %.1f %s",label,v,unit);c.text(38,y,buf,2,white);y+=30;};
        if(p.flags&2)line("PING (RTT)",m.ping,"ms");
        if(p.flags&4)line("BITRATE",m.bitrate,"Mbps");
        if(p.flags&8)line("FPS",m.fps,"");
        if(p.flags&16){if(m.lost<0)std::snprintf(buf,sizeof(buf),"LOST FRAMES: --");else std::snprintf(buf,sizeof(buf),"LOST FRAMES: %lld",m.lost);c.text(38,y,buf,2,white);}
    }
    if(!p.open)return;
    c.roundRect(1160,52,724,972,24,bg);
    c.text(1192,82,"VIDEO & NETWORK",4,white);
    c.text(1192,138,supported?"LIVE SDR IMAGE ADJUSTMENTS":"IMAGE FILTERS: SDR HARDWARE ONLY",2,green);
    constexpr const char* labels[]={"Picture profile","Brightness","Contrast","Saturation","Gamma","Warmth","Sharpness","Network HUD","Ping","Bitrate","FPS","Lost frames"};
    const int values[]={p.grade.brightness,p.grade.contrast,p.grade.saturation,p.grade.gamma,p.grade.warmth,p.grade.sharpness};
    for(int i=0;i<12;++i){
        const int y=182+i*59;
        if(i==p.row)c.roundRect(1180,y,684,52,9,focus);
        c.text(1196,y+14,labels[i],3,i==p.row?green:white);
        if(i==0)std::snprintf(buf,sizeof(buf),"%s",names[p.profile]);
        else if(i<=6)std::snprintf(buf,sizeof(buf),"%d",values[i-1]);
        else std::snprintf(buf,sizeof(buf),"%s",(p.flags&(1u<<(i-7)))?"ON":"OFF");
        c.text(1660,y+14,buf,3,i==p.row?green:white);
    }
    c.text(1192,916,"UP/DOWN: SELECT   LEFT/RIGHT: CHANGE",2,gray);
    c.text(1192,952,"CROSS: NEXT/TOGGLE   CIRCLE: CLOSE",2,gray);
    c.text(1192,984,"SQUARE: RESET IMAGE   OPTIONS+DOWN: CLOSE",2,gray);
}
}
