#pragma once
#include <stddef.h>
#include <stdint.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#define AVC_LIMIT (1024*1024)
static socklen_t address(struct sockaddr_un *sa){
    memset(sa,0,sizeof(*sa));
    sa->sun_family=AF_UNIX;
    const char name[]="mt5880.avc19";
    memcpy(sa->sun_path+1,name,sizeof(name)-1);
    return offsetof(struct sockaddr_un,sun_path)+sizeof(name);
}
static int peer_is(int s,unsigned uid){
    struct {int pid;unsigned uid,gid;} peer;
    socklen_t n=sizeof(peer);
    return !getsockopt(s,SOL_SOCKET,SO_PEERCRED,&peer,&n)&&n==sizeof(peer)&&peer.uid==uid;
}
static int transfer(int s,void *buf,size_t size,int writeOut){
    unsigned char *p=(unsigned char*)buf;
    while(size){
        ssize_t n=writeOut?send(s,p,size,MSG_NOSIGNAL):read(s,p,size);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)return -1;
        p+=n;size-=n;
    }
    return 0;
}

// Control messages are one-way, between whole access units.
#define AVC_MUSIC_PLAY 0xffff0001u
#define AVC_MUSIC_PAUSE 0xffff0002u

#define AVC_WAIT_CLOCK 0xffff0003u
#define AVC_RUN_CLOCK 0xffff0004u
struct ClockReply { uint32_t running, videoMs; };
