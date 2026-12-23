// Reproduce init's media service credentials, adding only the gralloc UMP group.
#include <unistd.h>
#include <sys/types.h>
#include <grp.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <errno.h>
int main(){
    if(setsid()<0 && errno!=EPERM)return 1;
    signal(SIGHUP,SIG_IGN);
    gid_t groups[]={1006,1026,1031,3001,3002,3003,3007,2901};
    if(setgroups(sizeof(groups)/sizeof(*groups),groups)||setgid(1005)||setuid(1013))return 1;
    setenv("LD_LIBRARY_PATH","/dev/avc19:/system/lib",1);
    umask(0077);
    for(int attempt=0;attempt<3;attempt++){
        pid_t child=fork();
        if(child==0){
            prctl(PR_SET_PDEATHSIG,SIGTERM,0,0,0);
            if(getppid()==1)_exit(1);
            execl("/system/bin/mediaserver","/system/bin/mediaserver",(char*)0);
            _exit(2);
        }
        if(child<0)return 3;
        int status;
        while(waitpid(child,&status,0)<0 && errno==EINTR){}
        sleep(2);
    }
    return 4;
}
