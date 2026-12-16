#include "../native/signals.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static unsigned char a[160*90],b[160*90];
int main(void){
    uint32_t old[15]={0},next[15]={0};
    assert(!mars_bounds(old,next,5,3).pixels);
    next[14]=0xff000000;
    MarsBounds box=mars_bounds(old,next,5,3);
    assert(box.pixels==1 && box.x==4 && box.y==2 && box.w==1 && box.h==1);
    next[1]=1;
    box=mars_bounds(old,next,5,3);
    assert(box.pixels==2 && box.x==1 && box.y==0 && box.w==4 && box.h==3);
    assert(mars_delta(a,b,160,90).mean==0);
    b[159+89*160]=255;
    MarsDelta last=mars_delta(a,b,160,90);
    assert(last.x==152 && last.y==88 && last.peak>0);
    assert(fabs(last.mean-1./14400)<1e-10);
    memset(b,255,sizeof b);assert(mars_delta(a,b,160,90).mean==1);
    unsigned char px[]={50,80,100,128,10,20,30,255};
    mars_straight(px,2);assert(px[0]==100 && px[1]==159 && px[2]==199 && px[6]==30);
    float audio[4]={0,0,1,-1};assert(fabs(mars_rms(audio,4)-sqrt(.5))<1e-8);
    assert(mars_rms(NULL,0)==0);
    clock_t start=clock();int hits=0;
    memset(b,0,sizeof b);
    for(int i=0;i<7200;i++){
        int k=(i*29)%14400;b[k]=i%97==0?255:0;
        hits+=mars_delta(a,b,160,90).peak>0;
        b[k]=0;
    }
    assert(hits==75);
    printf("Detected %d/75 synthetic single-pixel impulses across 7,200 pre-sampled 160x90 planes in %.3f CPU seconds. No capture, encode or decode included.\n",hits,(clock()-start)/(double)CLOCKS_PER_SEC);
}
