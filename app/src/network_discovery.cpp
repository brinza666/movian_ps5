// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_discovery.hpp"
#include "network.hpp"
#include "network_runtime.hpp"
#include <algorithm>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

namespace movian::network {
namespace {
constexpr char smb_name[]="_smb._tcp.local",ftp_name[]="_ftp._tcp.local";
std::uint64_t millis() noexcept {timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);return std::uint64_t(t.tv_sec)*1000+t.tv_nsec/1000000;}
unsigned u16(const std::uint8_t *p){return unsigned(p[0])*256+p[1];}
std::uint32_t u32(const std::uint8_t *p){return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|(std::uint32_t(p[2])<<8)|p[3];}
bool local(std::uint32_t ip,bool loopback){return (ip>>24)==10||(ip>>20)==0xac1||(ip>>16)==0xc0a8||(ip>>16)==0xa9fe||(loopback&&(ip>>24)==127);}
bool nonblock(int fd){
#if defined(__PROSPERO__)
    int yes=1;return setsockopt(fd,SOL_SOCKET,0x1200,&yes,sizeof yes)==0;
#else
    const int flags=fcntl(fd,F_GETFL,0);return flags>=0&&fcntl(fd,F_SETFL,flags|O_NONBLOCK)==0;
#endif
}
// RFC 1035 compressed names, bounded hops/labels/length. Reject unsupported
// control/dot label bytes instead of interpreting them as service delimiters.
bool name(const std::uint8_t *data,std::size_t size,std::size_t &pos,char (&out)[256]){
    std::size_t cursor=pos,written=0;bool jumped=false;
    for(unsigned hops=0;hops<128;++hops){
        if(cursor>=size)return false;
        const unsigned n=data[cursor++];
        if((n&0xc0)==0xc0){
            if(cursor>=size)return false;
            const std::size_t target=((n&63)<<8)|data[cursor++];
            if(target>=cursor-2)return false; // backwards compression only; no loops
            if(!jumped){pos=cursor;jumped=true;}cursor=target;continue;
        }
        if(n&0xc0)return false;
        if(!n){if(!jumped)pos=cursor;out[written]=0;return written>0;}
        if(cursor+n>size||written+(written?1:0)+n>=sizeof out)return false;
        if(written)out[written++]='.';
        for(unsigned i=0;i<n;++i){const auto c=data[cursor++];if(c<32||c==127||c=='.')return false;out[written++]=static_cast<char>(c);}
    }
    return false;
}
void encode_name(std::uint8_t *packet,std::size_t &n,const char *text){
    while(*text){const auto len=std::strcspn(text,".");packet[n++]=static_cast<std::uint8_t>(len);std::memcpy(packet+n,text,len);n+=len;text+=len;if(*text)++text;}
    packet[n++]=0;
}
}
void ServiceDiscovery::cancel() noexcept {if(fd_>=0)::close(fd_);fd_=-1;}
bool ServiceDiscovery::start() noexcept {return begin(0xe00000fb,5353,false);}
#ifdef MOVIAN_DISCOVERY_TEST
bool ServiceDiscovery::start_test(unsigned port) noexcept {return begin(0x7f000001,port,true);}
#endif
bool ServiceDiscovery::begin(std::uint32_t address,unsigned port,bool loopback) noexcept {
    cancel();count_=records_=0;failed_=false;loopback_=loopback;port_=static_cast<std::uint16_t>(port);
    if(port==0||port>65535){failed_=true;return false;}
#if defined(__PROSPERO__)
    if(initialize_native()<0){failed_=true;return false;}
#endif
    const auto now=millis();id_=static_cast<std::uint16_t>((now%65535)+1);
    fd_=socket(AF_INET,SOCK_DGRAM,0);
    bool bound=false;
    if(fd_>=0&&nonblock(fd_)){
        sockaddr_in src{};
#if defined(__PROSPERO__)
        src.sin_len=sizeof src;
#endif
        src.sin_family=AF_INET;src.sin_addr.s_addr=htonl(loopback?0x7f000001:0);
        for(unsigned i=0;i<dynamic_attempts;++i){src.sin_port=htons(dynamic_port(static_cast<unsigned>(now),i));if(bind(fd_,reinterpret_cast<sockaddr *>(&src),sizeof src)==0){bound=true;break;}}
    }
    if(!bound){cancel();failed_=true;return false;}
    if(!loopback){const unsigned char ttl=255;if(setsockopt(fd_,IPPROTO_IP,IP_MULTICAST_TTL,&ttl,sizeof ttl)!=0){cancel();failed_=true;return false;}}
    // Legacy unicast DNS-SD query (RFC 6762 §6.7) from a non-5353 port; one
    // multicast request, responders unicast to our source port and echo ID.
    std::uint8_t packet[128]{};packet[0]=id_>>8;packet[1]=id_&255;packet[5]=2;
    std::size_t n=12;
    for(const char *service:{smb_name,ftp_name}){encode_name(packet,n,service);packet[n++]=0;packet[n++]=12;packet[n++]=0;packet[n++]=1;}
    sockaddr_in dest{};
#if defined(__PROSPERO__)
    dest.sin_len=sizeof dest;
#endif
    dest.sin_family=AF_INET;dest.sin_port=htons(port_);dest.sin_addr.s_addr=htonl(address);
    if(sendto(fd_,packet,n,0,reinterpret_cast<sockaddr *>(&dest),sizeof dest)!=static_cast<ssize_t>(n)){cancel();failed_=true;return false;}
    deadline_=now+2000;return true;
}
bool ServiceDiscovery::poll() noexcept {
    if(fd_<0)return false;
    if(millis()>=deadline_){cancel();return true;}
    bool changed=false;
    for(int i=0;i<8;++i){ // bounded work per UI tick
        std::uint8_t packet[1501];sockaddr_in from{};socklen_t length=sizeof from;
        const auto n=recvfrom(fd_,packet,sizeof packet,0,reinterpret_cast<sockaddr *>(&from),&length);
        if(n<0){if(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR)return changed;cancel();failed_=true;return true;}
        if(n<=1500&&from.sin_family==AF_INET&&ntohs(from.sin_port)==port_&&local(ntohl(from.sin_addr.s_addr),loopback_))
            changed=consume(packet,static_cast<std::size_t>(n))||changed;
    }
    return changed;
}
bool ServiceDiscovery::consume(const std::uint8_t *d,std::size_t size) noexcept {
    if(size<12||u16(d)!=id_||(u16(d+2)&0xfa0f)!=0x8000)return false;
    const unsigned q=u16(d+4),rr=u16(d+6)+u16(d+8)+u16(d+10);
    if(q>4||rr>32)return false;
    std::size_t pos=12;char owner[256];
    for(unsigned i=0;i<q;++i){if(!name(d,size,pos,owner)||pos+4>size)return false;pos+=4;}
    Record incoming[32]{};int used=0;
    for(unsigned i=0;i<rr;++i){
        if(!name(d,size,pos,owner)||pos+10>size)return false;
        const auto type=u16(d+pos),klass=u16(d+pos+2)&0x7fff,ttl=u32(d+pos+4),length=u16(d+pos+8);pos+=10;
        if(length>size-pos)return false;
        const auto end=pos+length;Record record{};record.type=static_cast<std::uint16_t>(type);std::strcpy(record.owner,owner);
        if(klass==1&&ttl){
            if(type==12){auto p=pos;if(!name(d,size,p,record.target)||p!=end)return false;incoming[used++]=record;}
            else if(type==33){if(length<7)return false;record.port=u16(d+pos+4);auto p=pos+6;if(!name(d,size,p,record.target)||p!=end)return false;if(record.port)incoming[used++]=record;}
            else if(type==1&&length==4){record.address=u32(d+pos);if(local(record.address,loopback_))incoming[used++]=record;}
        }
        pos=end;
    }
    if(pos!=size)return false;
    const int previous=count_;
    for(int i=0;i<used&&records_<48;++i){bool duplicate=false;
        for(int j=0;j<records_;++j){const auto &a=cache_[j],&b=incoming[i];if(a.type==b.type&&a.port==b.port&&a.address==b.address&&!strcasecmp(a.owner,b.owner)&&!strcasecmp(a.target,b.target))duplicate=true;}
        if(!duplicate)cache_[records_++]=incoming[i];
    }
    rebuild();return count_!=previous;
}
void ServiceDiscovery::rebuild() noexcept {
    count_=0;
    for(int i=0;i<records_&&count_<limit;++i){const auto &ptr=cache_[i];if(ptr.type!=12)continue;
        ServiceProtocol protocol;if(!strcasecmp(ptr.owner,smb_name))protocol=ServiceProtocol::smb;else if(!strcasecmp(ptr.owner,ftp_name))protocol=ServiceProtocol::ftp;else continue;
        const auto suffix=std::strlen(ptr.owner),len=std::strlen(ptr.target);
        if(len<=suffix+1||ptr.target[len-suffix-1]!='.'||strcasecmp(ptr.target+len-suffix,ptr.owner))continue;
        for(int j=0;j<records_&&count_<limit;++j){const auto &srv=cache_[j];if(srv.type!=33||strcasecmp(srv.owner,ptr.target))continue;
            for(int k=0;k<records_&&count_<limit;++k){const auto &a=cache_[k];if(a.type!=1||strcasecmp(a.owner,srv.target))continue;
                char host[16];std::snprintf(host,sizeof host,"%u.%u.%u.%u",a.address>>24,(a.address>>16)&255,(a.address>>8)&255,a.address&255);
                bool duplicate=false;for(int z=0;z<count_;++z)if(results_[z].protocol==protocol&&results_[z].port==srv.port&&!std::strcmp(results_[z].host,host))duplicate=true;
                if(duplicate)continue;
                auto &out=results_[count_++];out={};out.protocol=protocol;out.port=srv.port;std::strcpy(out.host,host);
                std::snprintf(out.name,sizeof out.name,"%.*s",static_cast<int>(std::min<std::size_t>(len-suffix-1,sizeof out.name-1)),ptr.target);
            }
        }
    }
}
int add_discovered(const DiscoveredService &service,const char *share) noexcept {
    if(!service.port||service.port>65535||!std::memchr(service.host,0,sizeof service.host))return -1;
    in_addr address{};if(inet_pton(AF_INET,service.host,&address)!=1||!local(ntohl(address.s_addr),
#ifdef MOVIAN_DISCOVERY_TEST
        true
#else
        false
#endif
    ))return -1;
    Connection candidate{};
    int n=0;
    if(service.protocol==ServiceProtocol::smb){
        if(!share||!*share||std::strlen(share)>120||!std::strcmp(share,".")||!std::strcmp(share,"..")||std::strpbrk(share,"/\\@?#\r\n"))return -1;
        n=std::snprintf(candidate.url,sizeof candidate.url,"smb2://%s:%u/%s",service.host,service.port,share);
    }else if(service.protocol==ServiceProtocol::ftp)n=std::snprintf(candidate.url,sizeof candidate.url,"ftp://%s:%u/",service.host,service.port);
    else return -1;
    if(n<0||static_cast<std::size_t>(n)>=sizeof candidate.url||!valid_url(candidate.url))return -1;
    auto &c=config();int free_slot=-1;
    for(int i=0;i<max_connections;++i){if(!std::strcmp(c.connections[i].url,candidate.url))return i;if(!c.connections[i].url[0]&&free_slot<0)free_slot=i;}
    if(free_slot<0)return -1;
    const auto previous=c.connections[free_slot];c.connections[free_slot]=candidate;
    if(!save()){c.connections[free_slot]=previous;return -1;}return free_slot;
}
} // namespace
