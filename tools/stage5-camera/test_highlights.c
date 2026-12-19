// Synthetic GRBG RAW10 patches. Check the actual demosaic and output path.
#include "x1e_isp.h"
#include <assert.h>
#include <stdio.h>
static void patch(unsigned r, unsigned g, unsigned b, unsigned char *rgb) {
    struct x1e_isp isp;
    x1e_isp_init(&isp,64);
    isp.wb[0]=1.46f; isp.wb[2]=1.8f;
    unsigned char raw[20]={0}, out[48]={0};
    for(unsigned y=0;y<4;y++) for(unsigned x=0;x<4;x++){
        unsigned v=(y&1)?((x&1)?g:b):((x&1)?r:g);
        raw[y*5+x]=v>>2; raw[y*5+4]|=(v&3)<<(x*2);
    }
    x1e_isp_process(&isp,raw,5,4,4,0,0,4,4,out,12,X1E_ISP_RGB,0);
    memcpy(rgb,out+15,3);
}
int main(void){
    unsigned char v[3];
    patch(1023,1023,1023,v);
    printf("saturated white RGB = %u %u %u\n",v[0],v[1],v[2]);
    fflush(stdout);
    if(v[0]!=255 || v[1]!=255 || v[2]!=255) return 1;
    patch(64,64,64,v); assert(!v[0]&&!v[1]&&!v[2]);
    patch(1023,100,90,v); assert(v[0]==255 && v[1]<35 && v[2]<35);
    patch(400,140,410,v); assert(v[0]>v[1]+60 && v[2]>v[1]+60);
    patch(940,1000,930,v); assert(v[1]>244);
    patch(190,248,166,v); assert(v[0]>115 && v[0]<126 && v[1]>115 && v[1]<126);
    patch(920,950,794,v);
    printf("partial clip RGB = %u %u %u\n",v[0],v[1],v[2]); fflush(stdout);
    if (v[1]+5<v[0] || v[1]+5<v[2]) return 2;
    patch(1000,950,400,v); assert(v[0] > v[2]+15);
    patch(900,300,890,v); assert(v[1]<100 && v[0]>230 && v[2]>230);
    for (unsigned g=960;g<=1020;g+=10)
        for (unsigned b=680;b<990;b+=30) {
            patch(930,g,b,v);
            assert(v[0]<=v[1]+3 && v[2]<=v[1]+3);
        }
    puts("highlight tests passed");
}
