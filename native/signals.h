#ifndef MARS_SIGNALS
#define MARS_SIGNALS
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <stdlib.h>
static inline void mars_straight(uint8_t *p,size_t n){
    for(size_t i=0;i<n;i++,p+=4){
        unsigned a=p[3];if(!a||a==255)continue;
        for(int k=0;k<3;k++){unsigned x=(p[k]*255u+a/2)/a;p[k]=x>255?255:x;}
    }
}
typedef struct{double mean,peak;int x,y;} MarsDelta;
static inline MarsDelta mars_delta(const uint8_t *a,const uint8_t *b,int w,int h){
    MarsDelta d={0};
    for(int y=0;y<h;y+=8)for(int x=0;x<w;x+=8){
        unsigned sum=0,count=0;
        for(int j=y;j<y+8&&j<h;j++)for(int i=x;i<x+8&&i<w;i++){
            sum+=abs((int)a[j*w+i]-(int)b[j*w+i]);count++;
        }
        double v=sum/(255.*count);if(v>d.peak){d.x=x;d.y=y;d.peak=v;}
        d.mean+=sum;
    }
    d.mean/=255.*w*h;return d;
}
static inline double mars_rms(const float *p,size_t n){
    double s=0;for(size_t i=0;i<n;i++)s+=p[i]*p[i];return n?sqrt(s/n):0;
}
#endif
