// SPDX-License-Identifier: GPL-3.0-or-later
// Controlled legacy-unicast mDNS fixture; only loopback, no provider/LAN scan.
#include "network_discovery.hpp"
#include "network.hpp"
#include <arpa/inet.h>
#include <cassert>
#include <cstring>
#include <cstdio>
#include <thread>
#include <vector>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
using namespace movian::network;
using Bytes=std::vector<std::uint8_t>;
static void u16(Bytes &b,unsigned n){b.push_back(n>>8);b.push_back(n&255);}
static void u32(Bytes &b,unsigned n){u16(b,n>>16);u16(b,n&65535);}
static void name(Bytes &b,const char *s){while(*s){const auto n=std::strcspn(s,".");b.push_back(n);b.insert(b.end(),s,s+n);s+=n;if(*s)++s;}b.push_back(0);}
static Bytes record(const char *owner,unsigned type,const Bytes &data){Bytes b;name(b,owner);u16(b,type);u16(b,1);u32(b,120);u16(b,data.size());b.insert(b.end(),data.begin(),data.end());return b;}
static Bytes target(const char *s){Bytes b;name(b,s);return b;}
static Bytes srv(unsigned port,const char *host){Bytes b;u16(b,0);u16(b,0);u16(b,port);name(b,host);return b;}
static Bytes response(unsigned id,const std::vector<Bytes> &records){Bytes b;u16(b,id);u16(b,0x8400);u16(b,0);u16(b,records.size());u16(b,0);u16(b,0);for(const auto &r:records)b.insert(b.end(),r.begin(),r.end());return b;}
int main(){
    mkdir("download0",0700);
    const int fd=socket(AF_INET,SOCK_DGRAM,0);assert(fd>=0);
    sockaddr_in local{};local.sin_family=AF_INET;local.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(bind(fd,reinterpret_cast<sockaddr *>(&local),sizeof local)==0);
    socklen_t sl=sizeof local;assert(getsockname(fd,reinterpret_cast<sockaddr *>(&local),&sl)==0);
    std::thread responder([&]{
        pollfd p{fd,POLLIN,0};assert(poll(&p,1,2000)==1);
        std::uint8_t query[256];sockaddr_in from{};socklen_t n=sizeof from;
        const auto sz=recvfrom(fd,query,sizeof query,0,reinterpret_cast<sockaddr *>(&from),&n);assert(sz>40&&query[5]==2);
        const unsigned id=unsigned(query[0])*256+query[1];assert(id!=0);
        auto send=[&](const Bytes &b){assert(sendto(fd,b.data(),b.size(),0,reinterpret_cast<sockaddr *>(&from),n)==static_cast<ssize_t>(b.size()));};
        // Split PTR/SRV/A across responses and duplicate one; malformed and
        // unsolicited transaction IDs must not publish incomplete services.
        send(response(id+1,{record("_ftp._tcp.local",12,target("Bogus._ftp._tcp.local"))}));
        // Typical compressed answer owner points back to its question.
        Bytes compressed;u16(compressed,id);u16(compressed,0x8400);u16(compressed,1);u16(compressed,1);u16(compressed,0);u16(compressed,0);
        name(compressed,"_smb._tcp.local");u16(compressed,12);u16(compressed,1);
        compressed.push_back(0xc0);compressed.push_back(12);u16(compressed,12);u16(compressed,1);u32(compressed,120);
        const auto instance=target("Fixture SMB._smb._tcp.local");u16(compressed,instance.size());compressed.insert(compressed.end(),instance.begin(),instance.end());send(compressed);
        const auto smb=record("_smb._tcp.local",12,target("Fixture SMB._smb._tcp.local"));
        const auto ftp=record("_ftp._tcp.local",12,target("Fixture FTP._ftp._tcp.local"));
        send(response(id,{smb,ftp,smb,record("_ftp._tcp.local",12,target("Outside._ftp._tcp.local"))}));
        send(response(id,{record("Fixture SMB._smb._tcp.local",33,srv(1445,"smb.local")),record("Fixture FTP._ftp._tcp.local",33,srv(2121,"ftp.local")),record("Outside._ftp._tcp.local",33,srv(21,"outside.local"))}));
        auto bad=response(id,{record("smb.local",1,{127,0,0,1})});bad.pop_back();send(bad);
        send(response(id,{record("smb.local",1,{127,0,0,1}),record("ftp.local",1,{127,0,0,1}),record("outside.local",1,{8,8,8,8})}));
        // Compressed owner pointing to itself is invalid and bounded.
        auto loop=response(id,{});loop[7]=1;loop.push_back(0xc0);loop.push_back(12);send(loop);
    });
    ServiceDiscovery discovery;assert(discovery.start_test(ntohs(local.sin_port)));
    for(int i=0;i<2500&&discovery.active();++i){discovery.poll();usleep(1000);}
    responder.join();close(fd);assert(!discovery.active()&&!discovery.failed()&&discovery.count()==2);
    DiscoveredService smb{},ftp{};
    for(int i=0;i<discovery.count();++i){const auto &s=discovery.result(i);assert(!std::strcmp(s.host,"127.0.0.1"));if(s.protocol==ServiceProtocol::smb)smb=s;else ftp=s;}
    assert(smb.port==1445&&ftp.port==2121);
    auto &cfg=config();auto &manual=cfg.connections[0];std::strcpy(manual.url,"ftp://127.0.0.1:29999/");std::strcpy(manual.user,"synthetic-user");std::strcpy(manual.password,"synthetic-pass");manual.remember=true;
    assert(save());
    assert(add_discovered(smb,nullptr)<0&&add_discovered(smb,"../bad")<0);
    assert(add_discovered(smb,"Media share")==1&&add_discovered(ftp,nullptr)==2);
    assert(add_discovered(ftp,nullptr)==2); // select duplicate, no extra slot
    assert(!std::strcmp(cfg.connections[1].url,"smb2://127.0.0.1:1445/Media share")&&!cfg.connections[1].password[0]);
    assert(!std::strcmp(cfg.connections[2].url,"ftp://127.0.0.1:2121/")&&!cfg.connections[2].user[0]);
    std::strcpy(cfg.connections[2].user,"temporary");std::strcpy(cfg.connections[2].password,"temporary-pass");cfg.connections[2].remember=false;
    assert(save());load();
    assert(!std::strcmp(cfg.connections[0].user,"synthetic-user")&&!std::strcmp(cfg.connections[0].password,"synthetic-pass"));
    assert(!cfg.connections[2].user[0]&&!cfg.connections[2].password[0]&&!cfg.connections[2].remember);
    assert(!std::strcmp(cfg.connections[1].url,"smb2://127.0.0.1:1445/Media share"));
    struct stat mode{};assert(stat("download0/network-private.bin",&mode)==0&&(mode.st_mode&0777)==0600);
    std::puts("DNS-SD: two loopback advertised endpoints, split/malformed/public-IP rejection, explicit share selection, slot/credential persistence passed");
}
