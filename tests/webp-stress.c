// Same libwebp one-shot encoder as Mars. No display, disk or GUI in this metric.
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <stdatomic.h>
#include <assert.h>
extern size_t WebPEncodeLosslessBGRA(const uint8_t*,int,int,int,uint8_t**);
extern uint8_t *WebPDecodeBGRA(const uint8_t*,size_t,int*,int*);
extern void WebPFree(void *);
enum {W=3840,H=2160};
static _Atomic int next,done;
static _Atomic unsigned long bytes;
static int total=1000;
static void *worker(void *ctx){
 (void)ctx;
 uint32_t *pixels=malloc(W*H*4);
 assert(pixels);
 for(int y=0;y<H;y++)for(int x=0;x<W;x++)pixels[y*W+x]=0xff151515u+((y/60+x/256)%2)*0x0c0c0c;
 for(;;){
    int id=atomic_fetch_add(&next,1);
    if(id>=total)break;
    for(int x=0;x<24;x++){
      uint32_t value=(id>>x)&1?0xffefefef:0xff171717;
      for(int y=40;y<80;y++)for(int i=0;i<40;i++)pixels[y*W+x*48+i]=value;
    }
    uint8_t *out=NULL;
    size_t n=WebPEncodeLosslessBGRA((uint8_t*)pixels,W,H,W*4,&out);
    assert(n>0);
    int w=0,h=0;uint8_t *decoded=WebPDecodeBGRA(out,n,&w,&h);
    assert(decoded&&w==W&&h==H&&!memcmp(decoded,pixels,W*H*4));
    WebPFree(decoded);WebPFree(out);
    atomic_fetch_add(&bytes,n);atomic_fetch_add(&done,1);
 }
 free(pixels);return NULL;
}
static double now(void){struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);return ts.tv_sec+ts.tv_nsec/1e9;}
int main(int argc,char **argv){
 int threads=argc>1?atoi(argv[1]):4;total=argc>2?atoi(argv[2]):1000;
 if(threads<1||threads>8||total<1||total>10000)return 2;
 pthread_t workers[8];double start=now();
 for(int i=0;i<threads;i++)assert(pthread_create(&workers[i],NULL,worker,NULL)==0);
 for(int i=0;i<threads;i++)pthread_join(workers[i],NULL);
 double elapsed=now()-start;
 printf("%d distinct synthetic 3840x2160 lossless WebP round trips, %d workers, %.3f s, %.2f fps, %lu encoded bytes. No screen or disk IO.\n",atomic_load(&done),threads,elapsed,total/elapsed,atomic_load(&bytes));
 return atomic_load(&done)==total?0:1;
}
