/*
 * AZTEC WARRIOR - VERSION 15
 * Cambios v15:
 *  - FIX COLISION JUGADOR: margen ampliado y deslizamiento mejorado para
 *    evitar que el jugador se atasque con paredes a sus espaldas
 *  - RESISTENCIA NIVEL 3: jugador recibe 40% menos daño en nivel 3,
 *    enemigos nivel 3 hacen menos daño, jefe también ajustado
 *  - FIX COLISION ENEMIGOS: radio de colision más robusto, los enemigos
 *    no pueden penetrar paredes bajo ninguna circunstancia
 *  - HUD TOP: nombres del ranking con espaciado corregido, no se amontonan
 *  - RECORDS: segundo y tercer lugar reseteados (solo queda el primero si existe)
 *  - MENU: se muestran las manos del azteca sosteniendo el arma en pantalla principal
 *
 * COMPILACION:
 *   Linux:   gcc aztec_warrior_v15.c -o aztec -lSDL2 -lSDL2_image -lSDL2_ttf -lSDL2_mixer -lm
 *   Windows: gcc aztec_warrior_v15.c -o aztec.exe -lSDL2 -lSDL2_image -lSDL2_ttf -lSDL2_mixer -lm
 *   macOS:   gcc aztec_warrior_v15.c -o aztec $(sdl2-config --cflags --libs) -lSDL2_image -lSDL2_ttf -lSDL2_mixer -lm
 */

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <SDL2/SDL_mixer.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>



static int SCREEN_WIDTH  = 1920;
static int SCREEN_HEIGHT = 1080;

#define TILE_SIZE      64
#define MAP_W1         24
#define MAP_H1         24
#define MAP_W2         36
#define MAP_H2         36
#define MAP_W3         48
#define MAP_H3         48
#define MAP_MAX        48
#define MAX_ENEMIES    60
#define MAX_BULLETS    200
#define MAX_COINS      50
#define MAX_HEARTS     15
#define MAX_AMMO_DROPS 20
#define MAX_PARTICLES  400
#define FOV_DEG        70.0f
#define JUMP_VELOCITY  5.0f
#define GRAVITY        12.0f
#define AUDIO_FREQ     44100
#define AUDIO_SAMPLES  1024
#define TEX_SIZE       128
#define NUM_TEXTURES   8

#define COLOR_GOLD  255,215,0
#define COLOR_JADE  0,168,107
#define COLOR_BLOOD 180,0,0
#define COLOR_AMMO  80,200,255

/* ═══════════════════════════ TEXTURAS ═══════════════════════════ */
typedef struct { Uint8 r,g,b; } TexPixel;
static TexPixel textures[NUM_TEXTURES][TEX_SIZE*TEX_SIZE];

static float noiseVal(int x,int y,int seed){
    int n=(x*1619+y*31337+seed*2053)^((x*1619+y*31337+seed*2053)>>8);
    n=(n*(n*n*60493+19990303)+1376312589)&0x7fffffff;
    return (float)n/0x7fffffff;
}
static float smoothNoise(float x,float y,int seed){
    int ix=(int)x,iy=(int)y;
    float fx=x-ix,fy=y-iy;
    float fx2=fx*fx*(3-2*fx),fy2=fy*fy*(3-2*fy);
    float v00=noiseVal(ix,iy,seed),v10=noiseVal(ix+1,iy,seed);
    float v01=noiseVal(ix,iy+1,seed),v11=noiseVal(ix+1,iy+1,seed);
    return v00+(v10-v00)*fx2+(v01-v00)*fy2+(v00-v10-v01+v11)*fx2*fy2;
}

static void genTexPyramid(void){
    int blockW=32,blockH=32;
    for(int y=0;y<TEX_SIZE;y++) for(int x=0;x<TEX_SIZE;x++){
        int by=y/blockH;
        int off=(by%2)?(blockW/2):0;
        int lx2=(x+off)%blockW;
        int ly=y%blockH;
        int isJoint=(lx2<=1||ly<=1);
        float n=smoothNoise(x*0.15f,y*0.15f,42)+0.5f*smoothNoise(x*0.3f,y*0.3f,99);
        n=n*0.5f+0.5f; if(n>1)n=1; if(n<0)n=0;
        Uint8 base=(Uint8)(160+n*50);
        if(isJoint){
            textures[0][y*TEX_SIZE+x]=(TexPixel){60,50,35};
        } else {
            float det=smoothNoise(x*0.6f,y*0.6f,7)*0.12f;
            textures[0][y*TEX_SIZE+x]=(TexPixel){
                (Uint8)(base+det*40),
                (Uint8)(base*0.82f+det*30),
                (Uint8)(base*0.55f+det*10)};
        }
        (void)blockH;
    }
}
static void genTexStone(void){
    for(int y=0;y<TEX_SIZE;y++) for(int x=0;x<TEX_SIZE;x++){
        float n=smoothNoise(x*0.12f,y*0.12f,11)+0.5f*smoothNoise(x*0.28f,y*0.28f,77)
               +0.25f*smoothNoise(x*0.55f,y*0.55f,33);
        n/=1.75f; if(n>1)n=1; if(n<0)n=0;
        float crack=smoothNoise(x*0.5f+0.3f,y*2.0f,55);
        int isCrack=(crack>0.72f);
        float moss=smoothNoise(x*0.2f,y*0.35f,19);
        Uint8 base=(Uint8)(100+n*70);
        if(isCrack){
            textures[1][y*TEX_SIZE+x]=(TexPixel){40,40,40};
        } else if(moss>0.6f){
            float m=(moss-0.6f)/0.4f;
            textures[1][y*TEX_SIZE+x]=(TexPixel){
                (Uint8)(base*(1-m*0.3f)),
                (Uint8)(base*(1-m*0.1f)+m*40),
                (Uint8)(base*(1-m*0.4f))};
        } else {
            textures[1][y*TEX_SIZE+x]=(TexPixel){base,(Uint8)(base*0.95f),(Uint8)(base*0.85f)};
        }
    }
}
static void genTexJade(void){
    for(int y=0;y<TEX_SIZE;y++) for(int x=0;x<TEX_SIZE;x++){
        float n=smoothNoise(x*0.1f,y*0.1f,3)+0.5f*smoothNoise(x*0.25f,y*0.25f,88);
        n=n/1.5f; if(n>1)n=1; if(n<0)n=0;
        float vein=sinf((x*0.15f+y*0.08f+smoothNoise(x*0.08f,y*0.08f,22)*8)*3.14f*2)*0.5f+0.5f;
        float vein2=sinf((x*0.05f-y*0.18f+smoothNoise(x*0.12f,y*0.12f,44)*5)*3.14f*2)*0.5f+0.5f;
        float isVein=(vein>0.85f||vein2>0.88f)?1.0f:0.0f;
        Uint8 gr=(Uint8)(80+n*88),rb=(Uint8)(50+n*57);
        if(isVein>0){
            textures[2][y*TEX_SIZE+x]=(TexPixel){200,230,210};
        } else {
            textures[2][y*TEX_SIZE+x]=(TexPixel){rb,(Uint8)(gr+40),rb};
        }
    }
}
static void genTexGold(void){
    for(int y=0;y<TEX_SIZE;y++) for(int x=0;x<TEX_SIZE;x++){
        float stripe=sinf(y*0.6f)*0.15f;
        float n=smoothNoise(x*0.2f,y*0.2f,66)*0.3f;
        float refl=smoothNoise((x+y)*0.1f,(x-y)*0.1f,13)*0.25f;
        float bright=0.7f+stripe+n+refl; if(bright>1.3f)bright=1.3f; if(bright<0.4f)bright=0.4f;
        int engrave=(x%16<2);
        if(engrave){
            textures[3][y*TEX_SIZE+x]=(TexPixel){160,130,0};
        } else {
            textures[3][y*TEX_SIZE+x]=(TexPixel){
                (Uint8)(215*bright),
                (Uint8)(175*bright),
                (Uint8)(0)};
        }
    }
}
static void genTexDoor(void){
    for(int y=0;y<TEX_SIZE;y++) for(int x=0;x<TEX_SIZE;x++){
        int lx=x%21;
        int isGap=(lx<=1);
        float grain=smoothNoise(x*0.08f,y*0.5f,7)*0.4f+smoothNoise(x*0.2f,y*1.2f,23)*0.2f;
        grain+=0.4f; if(grain>1)grain=1;
        int isHerr=((y>=28&&y<=36&&x>=8&&x<=118)||(y>=90&&y<=98&&x>=8&&x<=118));
        int isBolt=(((x==20||x==105)&&y>=28&&y<=98));
        if(isGap){
            textures[4][y*TEX_SIZE+x]=(TexPixel){30,20,10};
        } else if(isHerr||isBolt){
            float mn=smoothNoise(x*0.4f,y*0.4f,55)*0.2f+0.8f;
            textures[4][y*TEX_SIZE+x]=(TexPixel){(Uint8)(120*mn),(Uint8)(110*mn),(Uint8)(90*mn)};
        } else {
            textures[4][y*TEX_SIZE+x]=(TexPixel){
                (Uint8)(90*grain),(Uint8)(60*grain),(Uint8)(30*grain)};
        }
    }
}
static void genTexDark(void){
    for(int y=0;y<TEX_SIZE;y++) for(int x=0;x<TEX_SIZE;x++){
        float n=smoothNoise(x*0.14f,y*0.14f,8)+0.5f*smoothNoise(x*0.3f,y*0.3f,44);
        n=n/1.5f; if(n>1)n=1; if(n<0)n=0;
        float wet=smoothNoise(x*0.18f,y*0.1f+0.8f,31);
        float dampFactor=(y>TEX_SIZE*0.6f)?(wet*0.5f):0;
        float crack=smoothNoise(x*0.7f+0.1f,y*1.8f+0.3f,99);
        int isCrack=(crack>0.78f);
        Uint8 base=(Uint8)(45+n*55);
        if(isCrack){
            textures[5][y*TEX_SIZE+x]=(TexPixel){15,12,20};
        } else {
            textures[5][y*TEX_SIZE+x]=(TexPixel){
                (Uint8)(base*(1-dampFactor)*0.85f),
                (Uint8)(base*(1-dampFactor)*0.88f),
                (Uint8)(base*(1-dampFactor*0.5f))};
        }
    }
}
static void genTexLava(float gt){
    for(int y=0;y<TEX_SIZE;y++) for(int x=0;x<TEX_SIZE;x++){
        float rock=smoothNoise(x*0.13f,y*0.13f,77)+0.4f*smoothNoise(x*0.3f,y*0.3f,22);
        rock/=1.4f; if(rock>1)rock=1; if(rock<0)rock=0;
        float lv=sinf((x*0.2f+y*0.15f+gt*1.5f)*2.5f)*0.5f+0.5f;
        float lv2=sinf((x*0.1f-y*0.22f+gt*1.2f)*2.0f)*0.5f+0.5f;
        float lava=(lv*lv2);
        lava=lava*lava;
        int isLava=(lava>0.55f);
        Uint8 rb=(Uint8)(30+rock*50);
        if(isLava){
            float pulse=0.7f+0.3f*sinf(gt*4+x*0.3f+y*0.2f);
            textures[6][y*TEX_SIZE+x]=(TexPixel){(Uint8)(240*pulse),(Uint8)(80*pulse),0};
        } else {
            textures[6][y*TEX_SIZE+x]=(TexPixel){rb,(Uint8)(rb*0.6f),(Uint8)(rb*0.4f)};
        }
    }
}
static void genTexReserved(void){
    memcpy(textures[7],textures[1],sizeof(textures[1]));
}
static void initTextures(void){
    genTexPyramid(); genTexStone(); genTexJade(); genTexGold();
    genTexDoor(); genTexDark(); genTexLava(0.0f); genTexReserved();
    printf("[OK] Texturas 128x128 generadas\n");
}
static int tileToTex(int tileType){
    switch(tileType){
        case 2: return 0;
        case 1: return 1;
        case 3: return 2;
        case 4: return 3;
        case 5: return 4;
        case 6: return 5;
        case 7: return 6;
        default:return 1;
    }
}

/* ═══════════════════════════ AUDIO ═══════════════════════════ */
static Mix_Chunk* sndShoot  = NULL;
static Mix_Chunk* sndHit    = NULL;
static Mix_Chunk* sndPickup = NULL;
static Mix_Music* musLevel1 = NULL;
static Mix_Music* musLevel2 = NULL;
static Mix_Music* musLevel3 = NULL;
static int audioOK = 0;

static Mix_Chunk* chunkFromPCM(Sint16* samples,int numSamples){
    int dataBytes=numSamples*sizeof(Sint16),totalBytes=44+dataBytes;
    Uint8* buf=(Uint8*)malloc(totalBytes); if(!buf)return NULL;
    memcpy(buf,"RIFF",4);*(Uint32*)(buf+4)=(Uint32)(totalBytes-8);
    memcpy(buf+8,"WAVE",4);memcpy(buf+12,"fmt ",4);*(Uint32*)(buf+16)=16;
    *(Uint16*)(buf+20)=1;*(Uint16*)(buf+22)=1;
    *(Uint32*)(buf+24)=AUDIO_FREQ;*(Uint32*)(buf+28)=AUDIO_FREQ*2;
    *(Uint16*)(buf+32)=2;*(Uint16*)(buf+34)=16;
    memcpy(buf+36,"data",4);*(Uint32*)(buf+40)=(Uint32)dataBytes;
    memcpy(buf+44,samples,dataBytes);
    SDL_RWops* rw=SDL_RWFromMem(buf,totalBytes);
    Mix_Chunk* chunk=Mix_LoadWAV_RW(rw,1); free(buf); return chunk;
}
static Mix_Chunk* makeSoundShoot(void){
    int n=AUDIO_FREQ/8; Sint16* s=(Sint16*)malloc(n*sizeof(Sint16));
    for(int i=0;i<n;i++){float t=(float)i/AUDIO_FREQ,env=expf(-t*40.0f);
        float wave=sinf(2*(float)M_PI*200*t)+0.5f*sinf(2*(float)M_PI*400*t)+0.3f*sinf(2*(float)M_PI*800*t);
        s[i]=(Sint16)(wave*env*18000);}
    Mix_Chunk* c=chunkFromPCM(s,n); free(s); return c;
}
static Mix_Chunk* makeSoundHit(void){
    int n=AUDIO_FREQ/12; Sint16* s=(Sint16*)malloc(n*sizeof(Sint16));
    for(int i=0;i<n;i++){float t=(float)i/AUDIO_FREQ,env=expf(-t*60.0f);
        float noise=((float)rand()/RAND_MAX*2.0f-1.0f),tone=sinf(2*(float)M_PI*80*t);
        s[i]=(Sint16)((noise*0.7f+tone*0.3f)*env*22000);}
    Mix_Chunk* c=chunkFromPCM(s,n); free(s); return c;
}
static Mix_Chunk* makeSoundPickup(void){
    int n=AUDIO_FREQ/5; Sint16* s=(Sint16*)malloc(n*sizeof(Sint16));
    float freqs[3]={523.25f,659.25f,783.99f}; int seg=n/3;
    for(int k=0;k<3;k++) for(int i=0;i<seg&&(k*seg+i)<n;i++){
        float t=(float)i/AUDIO_FREQ,env=expf(-t*15.0f)*(1.0f-(float)i/seg*0.3f);
        s[k*seg+i]=(Sint16)(sinf(2*(float)M_PI*freqs[k]*t)*env*14000);}
    Mix_Chunk* c=chunkFromPCM(s,n); free(s); return c;
}

static Mix_Music* makeMusicLevel1(void){
    int total=AUDIO_FREQ*16;
    Sint16* s=(Sint16*)calloc(total,sizeof(Sint16)); if(!s)return NULL;
    static const float HERO[]={261.63f,293.66f,329.63f,392.0f,440.0f,
                                523.25f,587.33f,659.25f,784.0f,880.0f};
    int melPat[]={0,2,4,5,4,2,5,7,6,5,4,7,5,4,2,0,
                  2,4,5,7,9,8,7,5,4,5,7,5,4,2,4,0};
    int melDur=(int)(AUDIO_FREQ*0.35f);
    for(int n=0;n<32;n++){
        float f=HERO[melPat[n]];
        int start=n*melDur;
        for(int i=0;i<melDur&&start+i<total;i++){
            float t=(float)i/AUDIO_FREQ;
            float att=(float)i/(melDur*0.06f); if(att>1.0f)att=1.0f;
            float rel=1.0f-(float)i/melDur; rel=rel*rel;
            float env=att*rel;
            float vib=1.0f+0.012f*sinf(2*(float)M_PI*6.0f*t);
            float wave=sinf(2*(float)M_PI*f*vib*t)*0.75f
                      +sinf(2*(float)M_PI*f*2*vib*t)*0.18f
                      +sinf(2*(float)M_PI*f*3*vib*t)*0.06f;
            int idx=start+i;
            int mix=(int)s[idx]+(Sint16)(wave*env*9000);
            if(mix>32767)mix=32767;if(mix<-32768)mix=-32768;
            s[idx]=(Sint16)mix;
        }
    }
    float bpm=128.0f;
    int beatDur=(int)(AUDIO_FREQ*60.0f/bpm);
    int totalBeats=(int)((float)total/beatDur);
    for(int b=0;b<totalBeats;b++){
        int beat=b%4;
        float vol=(beat==0)?1.0f:(beat==2)?0.75f:0.45f;
        int bs=b*beatDur;
        int dd=(int)(AUDIO_FREQ*0.08f);
        for(int i=0;i<dd&&bs+i<total;i++){
            float t=(float)i/AUDIO_FREQ;
            float env=expf(-t*28.0f);
            float drum=sinf(2*(float)M_PI*90.0f*t)*0.6f+sinf(2*(float)M_PI*55.0f*t)*0.4f;
            int idx=bs+i;
            int mix=(int)s[idx]+(Sint16)(drum*env*vol*16000);
            if(mix>32767)mix=32767;if(mix<-32768)mix=-32768;
            s[idx]=(Sint16)mix;
        }
        if(beat==1||beat==3){
            int ss=bs+beatDur/2;
            int sd=(int)(AUDIO_FREQ*0.04f);
            for(int i=0;i<sd&&ss+i<total;i++){
                float t=(float)i/AUDIO_FREQ;
                float env=expf(-t*60.0f);
                float noise=((float)rand()/RAND_MAX*2-1);
                int idx=ss+i;
                int mix=(int)s[idx]+(Sint16)(noise*env*5000);
                if(mix>32767)mix=32767;if(mix<-32768)mix=-32768;
                s[idx]=(Sint16)mix;
            }
        }
    }
    float chordNotes[4][3]={{261.63f,329.63f,392.0f},{293.66f,369.99f,440.0f},
                             {349.23f,440.0f,523.25f},{329.63f,392.0f,493.88f}};
    int chordDur=beatDur*2;
    int totalChords=total/chordDur;
    for(int c=0;c<totalChords;c++){
        int ci=c%4;
        int cs=c*chordDur;
        for(int i=0;i<chordDur&&cs+i<total;i++){
            float t=(float)i/AUDIO_FREQ;
            float att=(float)i/(chordDur*0.1f); if(att>1)att=1;
            float rel=1.0f-(float)i/chordDur; rel=rel*0.6f+0.4f;
            float env=att*rel*0.28f;
            float wave=0;
            for(int h=0;h<3;h++)
                wave+=sinf(2*(float)M_PI*chordNotes[ci][h]*t);
            int idx=cs+i;
            int mix=(int)s[idx]+(Sint16)(wave*env*4000);
            if(mix>32767)mix=32767;if(mix<-32768)mix=-32768;
            s[idx]=(Sint16)mix;
        }
    }
    int dB=total*sizeof(Sint16),tB=44+dB;
    Uint8* buf=(Uint8*)malloc(tB);
    memcpy(buf,"RIFF",4);*(Uint32*)(buf+4)=(Uint32)(tB-8);
    memcpy(buf+8,"WAVE",4);memcpy(buf+12,"fmt ",4);*(Uint32*)(buf+16)=16;
    *(Uint16*)(buf+20)=1;*(Uint16*)(buf+22)=1;
    *(Uint32*)(buf+24)=AUDIO_FREQ;*(Uint32*)(buf+28)=AUDIO_FREQ*2;
    *(Uint16*)(buf+32)=2;*(Uint16*)(buf+34)=16;
    memcpy(buf+36,"data",4);*(Uint32*)(buf+40)=(Uint32)dB;
    memcpy(buf+44,s,dB); free(s);
    SDL_RWops* rw=SDL_RWFromMem(buf,tB);
    Mix_Music* m=Mix_LoadMUS_RW(rw,0); return m;
}

static Mix_Music* makeMusicLevel2(void){
    int total=AUDIO_FREQ*6; Sint16* s=(Sint16*)calloc(total,sizeof(Sint16)); if(!s)return NULL;
    static const float MINOR[]={110.0f,123.47f,130.81f,146.83f,164.81f,174.61f,196.0f};
    float bassNotes[]={55.0f,61.74f,55.0f,49.0f,55.0f,61.74f,49.0f,55.0f};
    int beatDur=(int)(AUDIO_FREQ*0.75f);
    for(int b=0;b<8;b++){float f=bassNotes[b];int bs=b*beatDur,nd=(int)(beatDur*0.7f);
        for(int i=0;i<nd;i++){int idx=bs+i;if(idx>=total)break;
            float t=(float)i/AUDIO_FREQ,env=expf(-t*5.0f);
            float wave=sinf(2*(float)M_PI*f*t)+0.4f*sinf(2*(float)M_PI*f*2*t)+0.15f*sinf(2*(float)M_PI*f*3*t);
            if(wave>1.2f)wave=1.2f;if(wave<-1.2f)wave=-1.2f;
            int mix=(int)s[idx]+(Sint16)(wave/1.2f*env*11000);
            if(mix>32767)mix=32767;if(mix<-32768)mix=-32768;s[idx]=(Sint16)mix;}}
    int melPat[]={0,2,1,3,0,4,2,1};
    for(int n=0;n<8;n++){float f=MINOR[melPat[n]]*2;int ms2=n*beatDur;
        for(int i=0;i<beatDur;i++){int idx=ms2+i;if(idx>=total)break;
            float t=(float)i/AUDIO_FREQ,att=(float)i/(beatDur*0.05f);if(att>1)att=1;
            float env=att*(1.0f-(float)i/beatDur)*0.5f,wave=sinf(2*(float)M_PI*f*t)+0.2f*sinf(2*(float)M_PI*f*2*t);
            int mix=(int)s[idx]+(Sint16)(wave/1.2f*env*6000);
            if(mix>32767)mix=32767;if(mix<-32768)mix=-32768;s[idx]=(Sint16)mix;}}
    int dp=(int)(AUDIO_FREQ*0.375f),nd2=total/dp;
    for(int d=0;d<nd2;d++){int ds=d*dp,dd=AUDIO_FREQ/20;
        for(int i=0;i<dd;i++){int idx=ds+i;if(idx>=total)break;
            float t=(float)i/AUDIO_FREQ,env=expf(-t*80.0f);
            float noise=((float)rand()/RAND_MAX*2-1)*0.6f,tone=sinf(2*(float)M_PI*60*t);
            int mix=(int)s[idx]+(Sint16)((noise+tone)*env*13000);
            if(mix>32767)mix=32767;if(mix<-32768)mix=-32768;s[idx]=(Sint16)mix;}}
    int dB=total*sizeof(Sint16),tB=44+dB; Uint8* buf=(Uint8*)malloc(tB);
    memcpy(buf,"RIFF",4);*(Uint32*)(buf+4)=(Uint32)(tB-8);
    memcpy(buf+8,"WAVE",4);memcpy(buf+12,"fmt ",4);*(Uint32*)(buf+16)=16;
    *(Uint16*)(buf+20)=1;*(Uint16*)(buf+22)=1;
    *(Uint32*)(buf+24)=AUDIO_FREQ;*(Uint32*)(buf+28)=AUDIO_FREQ*2;
    *(Uint16*)(buf+32)=2;*(Uint16*)(buf+34)=16;
    memcpy(buf+36,"data",4);*(Uint32*)(buf+40)=(Uint32)dB;
    memcpy(buf+44,s,dB); free(s);
    SDL_RWops* rw=SDL_RWFromMem(buf,tB); Mix_Music* m=Mix_LoadMUS_RW(rw,0); return m;
}

static Mix_Music* makeMusicLevel3(void){
    int total=AUDIO_FREQ*10;
    Sint16* s=(Sint16*)calloc(total,sizeof(Sint16)); if(!s)return NULL;
    static const float EPIC[]={110.0f,130.81f,146.83f,155.56f,
                                164.81f,174.61f,185.0f,196.0f,220.0f};
    float bassLine[]={0,2,0,3,0,2,4,1};
    int bassNoteDur=(int)(AUDIO_FREQ*0.18f);
    int totalBassNotes=total/bassNoteDur;
    for(int n=0;n<totalBassNotes;n++){
        float f=EPIC[(int)bassLine[n%8]]*0.5f;
        int bs=n*bassNoteDur;
        for(int i=0;i<bassNoteDur&&bs+i<total;i++){
            float t=(float)i/AUDIO_FREQ;
            float env=1.0f-expf(-t*30.0f);
            env*=(1.0f-(float)i/bassNoteDur*0.3f);
            float wave=sinf(2*(float)M_PI*f*t)
                      +0.5f*sinf(2*(float)M_PI*f*2*t)
                      +0.25f*sinf(2*(float)M_PI*f*3*t);
            if(wave>1.5f)wave=1.5f;if(wave<-1.5f)wave=-1.5f;
            int idx=bs+i;
            int mix=(int)s[idx]+(Sint16)(wave/1.5f*env*10000);
            if(mix>32767)mix=32767;if(mix<-32768)mix=-32768;
            s[idx]=(Sint16)mix;
        }
    }
    float bpm=160.0f;
    int beatDur=(int)(AUDIO_FREQ*60.0f/bpm);
    int totalBeats=total/beatDur;
    int drumPat[]={1,0,1,0, 1,1,0,1, 1,0,1,0, 1,1,1,0};
    for(int b=0;b<totalBeats;b++){
        if(!drumPat[b%16])continue;
        int beat=b%4;
        float vol=(beat==0)?1.2f:(beat==2)?0.9f:0.6f; if(vol>1)vol=1;
        int bs=b*beatDur;
        int dd=(int)(AUDIO_FREQ*0.05f);
        for(int i=0;i<dd&&bs+i<total;i++){
            float t=(float)i/AUDIO_FREQ;
            float env=expf(-t*40.0f);
            float drum=sinf(2*(float)M_PI*120.0f*t)*0.7f+sinf(2*(float)M_PI*70.0f*t)*0.3f;
            int idx=bs+i;
            int mix=(int)s[idx]+(Sint16)(drum*env*vol*18000);
            if(mix>32767)mix=32767;if(mix<-32768)mix=-32768;
            s[idx]=(Sint16)mix;
        }
    }
    int trompPat[]={0,4,3,2,4,6,5,4,3,5,4,3,2,4,3,0};
    int trompDur=(int)(AUDIO_FREQ*0.28f);
    for(int n=0;n<16;n++){
        float f=EPIC[trompPat[n]]*2;
        int ts=n*trompDur+(int)(AUDIO_FREQ*2.0f);
        for(int i=0;i<trompDur&&ts+i<total;i++){
            float t=(float)i/AUDIO_FREQ;
            float att=(float)i/(trompDur*0.04f); if(att>1)att=1;
            float rel=1.0f-(float)i/trompDur;
            float env=att*rel*0.7f;
            float wave=sinf(2*(float)M_PI*f*t)*0.6f
                      +sinf(2*(float)M_PI*f*3*t)*0.25f
                      +sinf(2*(float)M_PI*f*5*t)*0.1f
                      +sinf(2*(float)M_PI*f*7*t)*0.05f;
            int idx=ts+i;
            int mix=(int)s[idx]+(Sint16)(wave*env*11000);
            if(mix>32767)mix=32767;if(mix<-32768)mix=-32768;
            s[idx]=(Sint16)mix;
        }
    }
    int dB=total*sizeof(Sint16),tB=44+dB;
    Uint8* buf=(Uint8*)malloc(tB);
    memcpy(buf,"RIFF",4);*(Uint32*)(buf+4)=(Uint32)(tB-8);
    memcpy(buf+8,"WAVE",4);memcpy(buf+12,"fmt ",4);*(Uint32*)(buf+16)=16;
    *(Uint16*)(buf+20)=1;*(Uint16*)(buf+22)=1;
    *(Uint32*)(buf+24)=AUDIO_FREQ;*(Uint32*)(buf+28)=AUDIO_FREQ*2;
    *(Uint16*)(buf+32)=2;*(Uint16*)(buf+34)=16;
    memcpy(buf+36,"data",4);*(Uint32*)(buf+40)=(Uint32)dB;
    memcpy(buf+44,s,dB); free(s);
    SDL_RWops* rw=SDL_RWFromMem(buf,tB);
    Mix_Music* m=Mix_LoadMUS_RW(rw,0); return m;
}

static void initAudio(void){
    if(Mix_OpenAudio(AUDIO_FREQ,AUDIO_S16SYS,1,AUDIO_SAMPLES)<0){
        printf("[WARNING] SDL_mixer: %s\n",Mix_GetError());return;}
    Mix_AllocateChannels(8);
    sndShoot=makeSoundShoot(); sndHit=makeSoundHit(); sndPickup=makeSoundPickup();
    musLevel1=makeMusicLevel1(); musLevel2=makeMusicLevel2(); musLevel3=makeMusicLevel3();
    Mix_VolumeMusic(60); Mix_Volume(-1,90); audioOK=1;
    printf("[OK] Audio inicializado\n");
}
static void closeAudio(void){
    if(!audioOK)return; Mix_HaltMusic();
    if(sndShoot){Mix_FreeChunk(sndShoot);sndShoot=NULL;}
    if(sndHit){Mix_FreeChunk(sndHit);sndHit=NULL;}
    if(sndPickup){Mix_FreeChunk(sndPickup);sndPickup=NULL;}
    if(musLevel1){Mix_FreeMusic(musLevel1);musLevel1=NULL;}
    if(musLevel2){Mix_FreeMusic(musLevel2);musLevel2=NULL;}
    if(musLevel3){Mix_FreeMusic(musLevel3);musLevel3=NULL;}
    Mix_CloseAudio();
}
static void playSoundShoot(void)  {if(audioOK&&sndShoot)  Mix_PlayChannel(-1,sndShoot,0);}
static void playSoundHit(void)    {if(audioOK&&sndHit)    Mix_PlayChannel(-1,sndHit,0);}
static void playSoundPickup(void) {if(audioOK&&sndPickup) Mix_PlayChannel(-1,sndPickup,0);}
static void playMusicForLevel(int level){
    if(!audioOK)return;
    Mix_Music* m=(level==1)?musLevel1:(level==2)?musLevel2:musLevel3;
    if(!m)return;
    if(Mix_PlayingMusic())Mix_HaltMusic();
    Mix_PlayMusic(m,-1);
}

/* ═══════════════════════════ FUENTES ═══════════════════════════ */
static TTF_Font* fontBig=NULL,*fontSmall=NULL;
static void initFonts(void){
    if(TTF_Init()<0){printf("[WARNING] SDL_ttf: %s\n",TTF_GetError());return;}
    const char* cand[]={"PressStart2P-Regular.ttf","arial.ttf","C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/verdana.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/System/Library/Fonts/Helvetica.ttc",NULL};
    for(int i=0;cand[i]&&!fontSmall;i++){
        fontSmall=TTF_OpenFont(cand[i],14);
        if(fontSmall)fontBig=TTF_OpenFont(cand[i],28);}
    if(!fontBig||!fontSmall){printf("[WARNING] Fuente no encontrada\n");return;}
    TTF_SetFontOutline(fontBig,2);
    printf("[OK] Fuentes TTF cargadas\n");
}
static void closeFonts(void){
    if(fontBig){TTF_CloseFont(fontBig);fontBig=NULL;}
    if(fontSmall){TTF_CloseFont(fontSmall);fontSmall=NULL;}
    TTF_Quit();
}
static void drawTextPro(SDL_Renderer* r,TTF_Font* font,const char* text,int x,int y,Uint8 R,Uint8 G,Uint8 B){
    if(!font||!text||!text[0])return;
    SDL_Color col={R,G,B,255};
    SDL_Surface* surf=TTF_RenderText_Blended(font,text,col); if(!surf)return;
    SDL_Texture* tex=SDL_CreateTextureFromSurface(r,surf);
    if(tex){SDL_Rect d={x,y,surf->w,surf->h};SDL_RenderCopy(r,tex,NULL,&d);SDL_DestroyTexture(tex);}
    SDL_FreeSurface(surf);
}

/* ═══════════════════════════ TIPOS ═══════════════════════════ */
typedef enum{TILE_EMPTY=0,TILE_STONE_WALL,TILE_PYRAMID_WALL,TILE_JADE_WALL,
             TILE_GOLD_WALL,TILE_DOOR,TILE_DARK_WALL,TILE_LAVA_WALL}TileType;
typedef enum{STATE_MENU,STATE_PLAYING,STATE_LEVEL_TRANSITION,
             STATE_PAUSED,STATE_GAME_OVER,STATE_VICTORY,STATE_ENTER_NAME}GameState;
typedef enum{WEAPON_MACUAHUITL=0,WEAPON_ATLATL,WEAPON_BOW,WEAPON_COUNT}WeaponType;

typedef enum{
    AI_PATROL=0, AI_CHASE, AI_STRAFE, AI_RETREAT,
    AI_SHOOT,    AI_FLANK, AI_PINCER
} AIState;

static const float weaponCooldown [WEAPON_COUNT]={0.15f,0.25f,0.40f};
static const int   weaponDamage   [WEAPON_COUNT]={15,25,40};
static const float weaponBulletSpd[WEAPON_COUNT]={12.0f,14.0f,18.0f};
static const char* weaponNames    [WEAPON_COUNT]={"Macuahuitl","Atlatl","Arco"};

typedef struct{
    float x,y,angle,speed,z,velZ;
    int onGround,health,maxHealth,gold,ammo,kills;
    WeaponType currentWeapon;
    float shootCooldown,invulnerabilityTime,weaponBob,weaponSwing;
} Player;

typedef struct{
    float x,y,angle,speed,shootTimer,alertDistance;
    float moveTimer,stuckTimer,lastValidX,lastValidY;
    int health,maxHealth,active;
    AIState aiState;
    float aiTimer;
    float strafeDir;
    float walkCycle;
    int   burstCount;
    float burstTimer;
    float retreatTimer;
    int   squadRole;
    int   alertedBy;
    float coordTimer;
    float flankAngle;
} Enemy;

typedef struct{float x,y,dx,dy,life;int active,fromPlayer,damage;}Bullet;
typedef struct{float x,y,bobOffset;int active,value;}Coin;
typedef struct{float x,y,bobOffset;int active,healAmount;}Heart;
typedef struct{float x,y,bobOffset;int active,amount;}AmmoDrop;
typedef struct{float x,y,dx,dy,life,maxLife;int active;Uint8 r,g,b;}Particle;
typedef struct{float distance;int hit,side;TileType tileType;float wallX;}RayHit;

#define MAX_RECORDS 3
#define MAX_NAME    20
typedef struct{
    char  name[MAX_NAME+1];
    float time;
} Record;

static float* zBuffer   = NULL;
static Uint32* frameBuf = NULL;
static SDL_Texture* screenTex = NULL;

static void createScreenTexture(SDL_Renderer* r){
    if(screenTex){ SDL_DestroyTexture(screenTex); screenTex=NULL; }
    screenTex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888,
                                  SDL_TEXTUREACCESS_STREAMING,
                                  SCREEN_WIDTH, SCREEN_HEIGHT);
    if(frameBuf){ free(frameBuf); }
    frameBuf = (Uint32*)malloc(SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(Uint32));
    printf("[OK] FrameBuf %dx%d creado\n", SCREEN_WIDTH, SCREEN_HEIGHT);
}
static inline void fbPut(int x, int y, Uint8 rr, Uint8 gg, Uint8 bb){
    if((unsigned)x<(unsigned)SCREEN_WIDTH && (unsigned)y<(unsigned)SCREEN_HEIGHT)
        frameBuf[y*SCREEN_WIDTH+x] = (0xFF000000u)|((Uint32)rr<<16)|((Uint32)gg<<8)|bb;
}
static void __attribute__((unused)) fbFillRect(int x0,int y0,int w,int h,Uint8 rr,Uint8 gg,Uint8 bb){
    for(int y=y0;y<y0+h;y++) for(int x=x0;x<x0+w;x++) fbPut(x,y,rr,gg,bb);
}
static void fbFlush(SDL_Renderer* r){
    SDL_UpdateTexture(screenTex,NULL,frameBuf,SCREEN_WIDTH*sizeof(Uint32));
    SDL_RenderCopy(r,screenTex,NULL,NULL);
}

/* ═══════════ TEXTURAS SDL DE SPRITES ═══════════ */
static SDL_Texture* texSprite_corazon  = NULL;
static SDL_Texture* texSprite_moneda   = NULL;
static SDL_Texture* texSprite_municion = NULL;
static SDL_Texture* texPortada         = NULL;
static SDL_Texture* texSuelo           = NULL;
static int texSueloW = 64, texSueloH = 64;

static SDL_Texture* loadSpriteFromFile(SDL_Renderer* r, const char* path){
    SDL_Surface* surf = IMG_Load(path);
    if(!surf){ printf("[ERR] IMG_Load('%s'): %s\n", path, IMG_GetError()); return NULL; }
    SDL_Surface* rgba = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_RGBA8888, 0);
    SDL_FreeSurface(surf);
    if(!rgba) return NULL;
    SDL_LockSurface(rgba);
    Uint8* px = (Uint8*)rgba->pixels;
    int threshold = 40;
    for(int y=0;y<rgba->h;y++){
        for(int x=0;x<rgba->w;x++){
            Uint8* p = px + y*rgba->pitch + x*4;
            int r2=p[0], g2=p[1], b2=p[2];
            if(r2<threshold && g2<threshold && b2<threshold){
                p[3] = 0;
            } else if(r2<threshold*2 && g2<threshold*2 && b2<threshold*2){
                int bri = (r2+g2+b2)/3;
                p[3] = (Uint8)(255*(bri-threshold)/threshold);
                if(p[3]>255)p[3]=255;
            }
        }
    }
    SDL_UnlockSurface(rgba);
    SDL_Texture* tex = SDL_CreateTextureFromSurface(r, rgba);
    SDL_FreeSurface(rgba);
    if(tex) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    return tex;
}

static void initSprites(SDL_Renderer* r){
    int flags = IMG_INIT_PNG | IMG_INIT_JPG;
    if(!(IMG_Init(flags) & IMG_INIT_PNG)){
        printf("[WARNING] SDL_image PNG: %s\n", IMG_GetError());
    }
    texSprite_corazon  = loadSpriteFromFile(r, "corazon.png");
    texSprite_moneda   = loadSpriteFromFile(r, "moneda.png");
    texSprite_municion = loadSpriteFromFile(r, "municion.png");
    if(texSprite_corazon)  printf("[OK] corazon.png cargado\n");
    else                   printf("[WARNING] corazon.png no encontrado\n");
    if(texSprite_moneda)   printf("[OK] moneda.png cargado\n");
    else                   printf("[WARNING] moneda.png no encontrado\n");
    if(texSprite_municion) printf("[OK] municion.png cargado\n");
    else                   printf("[WARNING] municion.png no encontrado\n");
    /* Portada del menu — cargada sin eliminar fondo negro (es imagen completa) */
    {
        SDL_Surface* s = IMG_Load("portada.png");
        if(s){ texPortada = SDL_CreateTextureFromSurface(r,s); SDL_FreeSurface(s);
               printf("[OK] portada.png cargada\n"); }
        else  printf("[WARNING] portada.png no encontrada\n");
    }
    /* Loseta del suelo — se tilea en el raycaster */
    {
        SDL_Surface* s = IMG_Load("suelo.png");
        if(s){
            texSueloW = s->w; texSueloH = s->h;
            texSuelo = SDL_CreateTextureFromSurface(r,s);
            SDL_FreeSurface(s);
            printf("[OK] suelo.png cargada (%dx%d)\n", texSueloW, texSueloH);
        } else printf("[WARNING] suelo.png no encontrada\n");
    }
}
static void freeSprites(void){
    if(texSprite_corazon) { SDL_DestroyTexture(texSprite_corazon);  texSprite_corazon=NULL;  }
    if(texSprite_moneda)  { SDL_DestroyTexture(texSprite_moneda);   texSprite_moneda=NULL;   }
    if(texSprite_municion){ SDL_DestroyTexture(texSprite_municion); texSprite_municion=NULL; }
    if(texPortada)        { SDL_DestroyTexture(texPortada);         texPortada=NULL;         }
    if(texSuelo)          { SDL_DestroyTexture(texSuelo);           texSuelo=NULL;           }
    IMG_Quit();
}

static void drawSprite(SDL_Renderer* r, SDL_Texture* tex, int cx, int cy, int sz){
    if(!tex) return;
    SDL_Rect dst = { cx - sz/2, cy - sz/2, sz, sz };
    SDL_RenderCopy(r, tex, NULL, &dst);
}
static void drawSpriteBright(SDL_Renderer* r, SDL_Texture* tex,
                              int cx, int cy, int sz, Uint8 alpha){
    if(!tex) return;
    SDL_SetTextureAlphaMod(tex, alpha);
    SDL_Rect dst = { cx - sz/2, cy - sz/2, sz, sz };
    SDL_RenderCopy(r, tex, NULL, &dst);
    SDL_SetTextureAlphaMod(tex, 255);
}

typedef struct{
    SDL_Window* window;
    SDL_Renderer* renderer;
    GameState state;
    int level,mapW,mapH;
    float transitionTimer;
    Player player;
    Enemy    enemies  [MAX_ENEMIES];
    Bullet   bullets  [MAX_BULLETS];
    Coin     coins    [MAX_COINS];
    Heart    hearts   [MAX_HEARTS];
    AmmoDrop ammoDrops[MAX_AMMO_DROPS];
    Particle particles[MAX_PARTICLES];
    int worldMap[MAP_MAX][MAP_MAX];
    float slopeMap[MAP_MAX][MAP_MAX];
    float bossX,bossY,bossAngle,bossHP,bossMaxHP;
    int   bossActive,bossPhase;
    float bossMoveTimer,bossShootTimer,bossRageTimer;
    int enemyCount,coinsCollected,running,mouseShoot,mouseCaptured;
    Uint32 lastTime;
    float gameTime,deltaTime;
    float playTimer;
    int   timerRunning;
    Record records[MAX_RECORDS];
    char   nameInput[MAX_NAME+1];
    int    nameLen;
    int    newRecordSlot;
} Game;

/* ═══════════════════════════ UTILIDADES ═══════════════════════════ */
static inline float vec_dist(float x1,float y1,float x2,float y2){
    float dx=x2-x1,dy=y2-y1; return sqrtf(dx*dx+dy*dy);}

/* FIX v15: radio de colision diferenciado jugador / enemigo */
#define ENEMY_RADIUS  20.0f
#define PLAYER_MARGIN 16.0f   /* margen de colision del jugador (reducido para no atascarse) */

static int checkCollision(Game* g,float x,float y){
    int mx=(int)(x/TILE_SIZE),my=(int)(y/TILE_SIZE);
    if(mx<0||mx>=g->mapW||my<0||my>=g->mapH)return 1;
    TileType t=g->worldMap[my][mx];
    return(t!=TILE_EMPTY&&t!=TILE_DOOR);
}
/* Colision con radio para enemigos */
static int checkCollisionR(Game* g,float x,float y,float r){
    return checkCollision(g,x+r,y+r)||checkCollision(g,x-r,y+r)||
           checkCollision(g,x+r,y-r)||checkCollision(g,x-r,y-r);
}

/* ═══════════════════════════ RECORDS ═══════════════════════════ */
#define SCORES_FILE "scores.dat"
static void loadRecords(Game* g){
    for(int i=0;i<MAX_RECORDS;i++){snprintf(g->records[i].name,MAX_NAME+1,"---");g->records[i].time=99999.0f;}
    FILE* f=fopen(SCORES_FILE,"rb"); if(!f)return;
    for(int i=0;i<MAX_RECORDS;i++){
        if(fread(&g->records[i],sizeof(Record),1,f)!=1)break;
        g->records[i].name[MAX_NAME]='\0';}
    fclose(f);
}
static void saveRecords(Game* g){
    FILE* f=fopen(SCORES_FILE,"wb"); if(!f)return;
    for(int i=0;i<MAX_RECORDS;i++)fwrite(&g->records[i],sizeof(Record),1,f);
    fclose(f);
}
static int checkRecord(Game* g,float t){
    for(int i=0;i<MAX_RECORDS;i++)if(t<g->records[i].time)return i;
    return -1;
}
static void insertRecord(Game* g,int slot,const char* name,float t){
    for(int i=MAX_RECORDS-1;i>slot;i--)g->records[i]=g->records[i-1];
    snprintf(g->records[slot].name,MAX_NAME+1,"%s",name);
    g->records[slot].time=t;
    saveRecords(g);
}
static void formatTime(char* buf,float t){
    int m=(int)(t/60),sc=(int)(t)%60,cs=(int)((t-(int)t)*100);
    sprintf(buf,"%02d:%02d.%02d",m,sc,cs);
}

/* ═══════════════════════════ HELPERS GRAFICOS ═══════════════════════════ */
static void drawHeart(SDL_Renderer* r,int cx,int cy,int sz,Uint8 R,Uint8 G,Uint8 B){
    SDL_SetRenderDrawColor(r,R,G,B,255);int hs=sz/2;
    SDL_Rect bl={cx-sz/2,cy-sz/4,hs,hs};SDL_RenderFillRect(r,&bl);
    SDL_Rect br={cx,cy-sz/4,hs,hs};SDL_RenderFillRect(r,&br);
    SDL_Rect bo={cx-sz/2,cy,sz,sz/2};SDL_RenderFillRect(r,&bo);
    for(int row=0;row<sz/3;row++){int w=sz-row*2;SDL_Rect t={cx-w/2,cy+sz/2+row,w,1};SDL_RenderFillRect(r,&t);}
}
static void drawAmmoIcon(SDL_Renderer* r,int cx,int cy,int sz){
    SDL_SetRenderDrawColor(r,80,200,255,255);SDL_Rect b={cx-sz/4,cy-sz/2,sz/2,sz};SDL_RenderFillRect(r,&b);
    SDL_SetRenderDrawColor(r,40,120,200,255);SDL_Rect t={cx-sz/6,cy-sz/2-sz/4,sz/3,sz/4};SDL_RenderFillRect(r,&t);
    SDL_SetRenderDrawColor(r,200,230,255,255);SDL_Rect sh={cx-sz/8,cy-sz/3,sz/8,sz/3};SDL_RenderFillRect(r,&sh);
}
static void captureMouse(Game* g,int cap){
    g->mouseCaptured=cap;
    SDL_SetRelativeMouseMode(cap?SDL_TRUE:SDL_FALSE);
    SDL_ShowCursor(cap?SDL_DISABLE:SDL_ENABLE);
}

/* ═══════════════════════════ MAPAS ═══════════════════════════ */
static void generateMap1(Game* g){
    g->mapW=MAP_W1;g->mapH=MAP_H1;
    for(int y=0;y<MAP_H1;y++)for(int x=0;x<MAP_W1;x++)g->worldMap[y][x]=TILE_PYRAMID_WALL;
    int hR[]={3,7,11,15,19};
    for(int r=0;r<5;r++)for(int x=1;x<MAP_W1-1;x++)g->worldMap[hR[r]][x]=TILE_EMPTY;
    int vC[]={3,7,11,15,19};
    for(int c=0;c<5;c++)for(int y=1;y<MAP_H1-1;y++)g->worldMap[y][vC[c]]=TILE_EMPTY;
    for(int y=5;y<10;y++)for(int x=5;x<10;x++)g->worldMap[y][x]=TILE_EMPTY;
    for(int y=14;y<18;y++)for(int x=14;x<18;x++)g->worldMap[y][x]=TILE_EMPTY;
    for(int y=1;y<4;y++)for(int x=13;x<17;x++)g->worldMap[y][x]=TILE_EMPTY;
    for(int y=20;y<23;y++)for(int x=5;x<10;x++)g->worldMap[y][x]=TILE_EMPTY;
    for(int x=9;x<15;x++)g->worldMap[9][x]=TILE_EMPTY;
    for(int y=9;y<15;y++)g->worldMap[y][9]=TILE_EMPTY;
    for(int y=10;y<14;y++)for(int x=10;x<14;x++){
        if(y==10)g->worldMap[y][x]=TILE_GOLD_WALL;
        else if(x==10||x==13)g->worldMap[y][x]=TILE_GOLD_WALL;
        else if(y==13&&(x==10||x==13))g->worldMap[y][x]=TILE_GOLD_WALL;
        else g->worldMap[y][x]=TILE_EMPTY;}
    g->worldMap[5][5]=TILE_JADE_WALL;g->worldMap[5][18]=TILE_JADE_WALL;
    g->worldMap[18][5]=TILE_JADE_WALL;g->worldMap[18][18]=TILE_JADE_WALL;
    for(int i=0;i<15;i++){int rx=5+rand()%14,ry=5+rand()%14;
        if(g->worldMap[ry][rx]==TILE_PYRAMID_WALL)g->worldMap[ry][rx]=TILE_STONE_WALL;}
    g->worldMap[3][11]=TILE_DOOR;g->worldMap[11][3]=TILE_DOOR;g->worldMap[15][11]=TILE_DOOR;
}
static void generateMap2(Game* g){
    g->mapW=MAP_W2;g->mapH=MAP_H2;
    for(int y=0;y<MAP_H2;y++)for(int x=0;x<MAP_W2;x++)g->worldMap[y][x]=TILE_DARK_WALL;
    int hR[]={2,5,9,13,17,21,25,29,33};
    for(int r=0;r<9;r++)for(int x=1;x<MAP_W2-1;x++)g->worldMap[hR[r]][x]=TILE_EMPTY;
    int vC[]={2,5,9,13,17,21,25,29,33};
    for(int c=0;c<9;c++)for(int y=1;y<MAP_H2-1;y++)g->worldMap[y][vC[c]]=TILE_EMPTY;
    for(int y=3;y<9;y++)for(int x=3;x<9;x++)g->worldMap[y][x]=TILE_EMPTY;
    for(int y=3;y<9;y++)for(int x=27;x<33;x++)g->worldMap[y][x]=TILE_EMPTY;
    for(int y=27;y<33;y++)for(int x=3;x<9;x++)g->worldMap[y][x]=TILE_EMPTY;
    for(int y=27;y<33;y++)for(int x=27;x<33;x++)g->worldMap[y][x]=TILE_EMPTY;
    for(int y=10;y<16;y++)for(int x=10;x<16;x++)g->worldMap[y][x]=TILE_EMPTY;
    for(int y=10;y<16;y++)for(int x=20;x<26;x++)g->worldMap[y][x]=TILE_EMPTY;
    for(int y=20;y<26;y++)for(int x=10;x<16;x++)g->worldMap[y][x]=TILE_EMPTY;
    for(int y=20;y<26;y++)for(int x=20;x<26;x++)g->worldMap[y][x]=TILE_EMPTY;
    for(int y=15;y<21;y++)for(int x=15;x<21;x++){
        if(y==15||x==15||x==20)g->worldMap[y][x]=TILE_LAVA_WALL;
        else if(y==20&&(x==15||x==20))g->worldMap[y][x]=TILE_LAVA_WALL;
        else g->worldMap[y][x]=TILE_EMPTY;}
    g->worldMap[9][9]=TILE_JADE_WALL;g->worldMap[9][26]=TILE_JADE_WALL;
    g->worldMap[26][9]=TILE_JADE_WALL;g->worldMap[26][26]=TILE_JADE_WALL;
    for(int i=0;i<30;i++){int rx=3+rand()%30,ry=3+rand()%30;
        if(g->worldMap[ry][rx]==TILE_DARK_WALL)g->worldMap[ry][rx]=TILE_STONE_WALL;}
    for(int i=0;i<10;i++){int rx=5+rand()%26,ry=5+rand()%26;
        if(g->worldMap[ry][rx]==TILE_DARK_WALL)g->worldMap[ry][rx]=TILE_LAVA_WALL;}
    g->worldMap[5][17]=TILE_DOOR;g->worldMap[17][5]=TILE_DOOR;
    g->worldMap[29][17]=TILE_DOOR;g->worldMap[17][29]=TILE_DOOR;
}
static void generateMap3(Game* g){
    g->mapW=MAP_W3; g->mapH=MAP_H3;
    memset(g->slopeMap,0,sizeof(g->slopeMap));
    for(int y=0;y<MAP_H3;y++) for(int x=0;x<MAP_W3;x++) g->worldMap[y][x]=TILE_DARK_WALL;
    int hR[]={3,7,11,15,19,23,27,31,35,39,43};
    int vC[]={3,7,11,15,19,23,27,31,35,39,43};
    for(int r=0;r<11;r++) for(int x=1;x<MAP_W3-1;x++) g->worldMap[hR[r]][x]=TILE_EMPTY;
    for(int c=0;c<11;c++) for(int y=1;y<MAP_H3-1;y++) g->worldMap[y][vC[c]]=TILE_EMPTY;
    int rooms[4][4]={{2,2,10,10},{2,36,10,10},{36,2,10,10},{36,36,10,10}};
    for(int r=0;r<4;r++)
        for(int y=rooms[r][1];y<rooms[r][1]+rooms[r][3];y++)
            for(int x=rooms[r][0];x<rooms[r][0]+rooms[r][2];x++)
                g->worldMap[y][x]=TILE_EMPTY;
    for(int y=18;y<30;y++) for(int x=18;x<30;x++) g->worldMap[y][x]=TILE_EMPTY;
    for(int x=18;x<30;x++){g->worldMap[18][x]=TILE_GOLD_WALL;g->worldMap[29][x]=TILE_GOLD_WALL;}
    for(int y=18;y<30;y++){g->worldMap[y][18]=TILE_GOLD_WALL;g->worldMap[y][29]=TILE_GOLD_WALL;}
    g->worldMap[18][23]=TILE_EMPTY; g->worldMap[18][24]=TILE_EMPTY;
    g->worldMap[29][23]=TILE_EMPTY; g->worldMap[29][24]=TILE_EMPTY;
    g->worldMap[23][18]=TILE_EMPTY; g->worldMap[24][18]=TILE_EMPTY;
    g->worldMap[23][29]=TILE_EMPTY; g->worldMap[24][29]=TILE_EMPTY;
    int lava[][2]={{11,11},{11,35},{35,11},{35,35},{23,7},{23,39},{7,23},{39,23}};
    for(int i=0;i<8;i++){
        int ly=lava[i][0],lx=lava[i][1];
        for(int dy=-1;dy<=1;dy++) for(int dx=-1;dx<=1;dx++)
            if(g->worldMap[ly+dy][lx+dx]==TILE_PYRAMID_WALL||
               g->worldMap[ly+dy][lx+dx]==TILE_DARK_WALL)
                g->worldMap[ly+dy][lx+dx]=TILE_LAVA_WALL;
    }
    int jades[][2]={{5,5},{5,9},{9,5},{9,9},{5,39},{5,43},{9,39},{9,43},
                    {39,5},{43,5},{39,9},{43,9},{39,39},{43,39},{39,43},{43,43}};
    for(int i=0;i<16;i++) g->worldMap[jades[i][0]][jades[i][1]]=TILE_JADE_WALL;
    for(int x=12;x<=18;x++) g->slopeMap[11][x]=(float)(x-12)/6.0f;
    for(int x=12;x<=18;x++) g->slopeMap[35][x]=(float)(x-12)/6.0f;
    for(int y=12;y<=18;y++) g->slopeMap[y][11]=(float)(y-12)/6.0f;
    for(int x=29;x<=35;x++) g->slopeMap[23][x]=(float)(35-x)/6.0f;
    for(int i=0;i<60;i++){
        int rx=5+rand()%(MAP_W3-10), ry=5+rand()%(MAP_H3-10);
        if(g->worldMap[ry][rx]==TILE_DARK_WALL) g->worldMap[ry][rx]=TILE_STONE_WALL;
    }
    g->worldMap[7][23]=TILE_DOOR; g->worldMap[7][24]=TILE_DOOR;
    g->worldMap[39][23]=TILE_DOOR; g->worldMap[39][24]=TILE_DOOR;
    g->worldMap[23][7]=TILE_DOOR;  g->worldMap[24][7]=TILE_DOOR;
    g->worldMap[23][39]=TILE_DOOR; g->worldMap[24][39]=TILE_DOOR;
}

/* ═══════════════════════════ RAYCAST ═══════════════════════════ */
static RayHit castRay(Game* g,float ra){
    RayHit hit={1000.0f,0,0,TILE_EMPTY,0.0f};
    float rx=g->player.x,ry=g->player.y,rdx=cosf(ra),rdy=sinf(ra);
    for(int i=0;i<1200;i++){
        rx+=rdx*0.5f;ry+=rdy*0.5f;
        int mx=(int)(rx/TILE_SIZE),my=(int)(ry/TILE_SIZE);
        if(mx<0||mx>=g->mapW||my<0||my>=g->mapH){hit.distance=900.0f;return hit;}
        TileType tile=g->worldMap[my][mx];
        if(tile!=TILE_EMPTY){
            hit.hit=1;hit.tileType=tile;
            float dx=rx-g->player.x,dy=ry-g->player.y;
            hit.distance=sqrtf(dx*dx+dy*dy);
            float px=rx-rdx*0.5f,py=ry-rdy*0.5f;
            hit.side=((int)(px/TILE_SIZE)!=(int)(rx/TILE_SIZE))?1:0;
            if(hit.side==0) hit.wallX=fmodf(ry/TILE_SIZE,1.0f);
            else            hit.wallX=fmodf(rx/TILE_SIZE,1.0f);
            if(hit.wallX<0)hit.wallX+=1.0f;
            return hit;
        }
    }
    return hit;
}

/* ═══════════════════════════ PARTICULAS ═══════════════════════════ */
static void spawnParticles(Game* g,float x,float y,int cnt,Uint8 r,Uint8 gr,Uint8 b){
    int sp=0;
    for(int i=0;i<MAX_PARTICLES&&sp<cnt;i++)if(!g->particles[i].active){
        Particle* p=&g->particles[i];p->active=1;p->x=x;p->y=y;
        float a=((float)rand()/RAND_MAX)*2*(float)M_PI,s=1+(float)rand()/RAND_MAX*3;
        p->dx=cosf(a)*s;p->dy=sinf(a)*s;
        p->life=p->maxLife=0.4f+(float)rand()/RAND_MAX*0.4f;
        p->r=r;p->g=gr;p->b=b;sp++;}
}
static void updateParticles(Game* g){
    for(int i=0;i<MAX_PARTICLES;i++){
        if(!g->particles[i].active)continue;
        g->particles[i].life-=g->deltaTime;
        if(g->particles[i].life<=0){g->particles[i].active=0;continue;}
        g->particles[i].x+=g->particles[i].dx;
        g->particles[i].y+=g->particles[i].dy;
        g->particles[i].dy+=0.08f;}
}

/* ═══════════════════════════ PICKUPS ═══════════════════════════ */
static void spawnCoin(Game* g,float x,float y,int val){
    for(int i=0;i<MAX_COINS;i++)if(!g->coins[i].active){
        g->coins[i]=(Coin){x,y,(float)(rand()%100)/100.f,1,val};break;}
}
static void updateCoins(Game* g){
    for(int i=0;i<MAX_COINS;i++){
        if(!g->coins[i].active)continue;
        if(vec_dist(g->coins[i].x,g->coins[i].y,g->player.x,g->player.y)<32){
            g->coins[i].active=0;g->player.gold+=g->coins[i].value;g->coinsCollected++;
            spawnParticles(g,g->coins[i].x,g->coins[i].y,8,COLOR_GOLD);playSoundPickup();}}
}
static void spawnHeart(Game* g,float x,float y,int hp){
    for(int i=0;i<MAX_HEARTS;i++)if(!g->hearts[i].active){
        g->hearts[i].active=1;g->hearts[i].x=x;g->hearts[i].y=y;
        g->hearts[i].healAmount=hp;g->hearts[i].bobOffset=((float)rand()/RAND_MAX)*6.28f;break;}
}
static void updateHearts(Game* g){
    for(int i=0;i<MAX_HEARTS;i++){
        if(!g->hearts[i].active)continue;
        if(vec_dist(g->hearts[i].x,g->hearts[i].y,g->player.x,g->player.y)<32){
            g->hearts[i].active=0;g->player.health+=g->hearts[i].healAmount;
            if(g->player.health>g->player.maxHealth)g->player.health=g->player.maxHealth;
            spawnParticles(g,g->hearts[i].x,g->hearts[i].y,12,220,80,120);playSoundPickup();}}
}
static void spawnAmmoDrop(Game* g,float x,float y,int amount){
    for(int i=0;i<MAX_AMMO_DROPS;i++)if(!g->ammoDrops[i].active){
        g->ammoDrops[i].active=1;g->ammoDrops[i].x=x;g->ammoDrops[i].y=y;
        g->ammoDrops[i].amount=amount;g->ammoDrops[i].bobOffset=((float)rand()/RAND_MAX)*6.28f;break;}
}
static void updateAmmoDrops(Game* g){
    for(int i=0;i<MAX_AMMO_DROPS;i++){
        if(!g->ammoDrops[i].active)continue;
        if(vec_dist(g->ammoDrops[i].x,g->ammoDrops[i].y,g->player.x,g->player.y)<32){
            g->ammoDrops[i].active=0;g->player.ammo+=g->ammoDrops[i].amount;
            if(g->player.ammo>999)g->player.ammo=999;
            spawnParticles(g,g->ammoDrops[i].x,g->ammoDrops[i].y,10,80,200,255);playSoundPickup();}}
}

/* ═══════════════════════════ BALAS ═══════════════════════════ */
static void shootBullet(Game* g,float x,float y,float angle,int fp,float bs,int dmg){
    for(int i=0;i<MAX_BULLETS;i++)if(!g->bullets[i].active){
        g->bullets[i].active=1;g->bullets[i].x=x;g->bullets[i].y=y;
        g->bullets[i].dx=cosf(angle)*bs;g->bullets[i].dy=sinf(angle)*bs;
        g->bullets[i].fromPlayer=fp;g->bullets[i].life=fp?2.5f:3.0f;
        g->bullets[i].damage=dmg;break;}
}
static void updateBullets(Game* g){
    for(int i=0;i<MAX_BULLETS;i++){
        Bullet* b=&g->bullets[i];if(!b->active)continue;
        b->life-=g->deltaTime;if(b->life<=0){b->active=0;continue;}
        float sx=b->dx/3,sy=b->dy/3;int hit=0;
        for(int s=0;s<3&&!hit;s++){
            b->x+=sx;b->y+=sy;
            if(checkCollision(g,b->x,b->y)){
                b->active=0;spawnParticles(g,b->x,b->y,4,200,200,100);hit=1;break;}
            if(b->fromPlayer){
                for(int j=0;j<g->enemyCount&&!hit;j++){
                    Enemy* e=&g->enemies[j];if(!e->active)continue;
                    if(vec_dist(b->x,b->y,e->x,e->y)<28){
                        e->health-=b->damage;b->active=0;hit=1;
                        spawnParticles(g,e->x,e->y,10,COLOR_BLOOD);playSoundHit();
                        if(e->health<=0){
                            e->active=0;g->player.kills++;
                            spawnCoin(g,e->x,e->y,50+g->level*25);
                            spawnParticles(g,e->x,e->y,20,COLOR_BLOOD);
                            if(rand()%100<30)spawnHeart(g,e->x,e->y,25);
                            if(rand()%100<50)spawnAmmoDrop(g,e->x+16,e->y+16,10+rand()%15);}}}
            } else {
                if(vec_dist(b->x,b->y,g->player.x,g->player.y)<28&&g->player.invulnerabilityTime<=0){
                    /* FIX v15: Nivel 3 recibe 40% menos daño de balas enemigas */
                    int dmg2=b->damage;
                    if(g->level==3) dmg2=(int)(dmg2*0.6f);
                    g->player.health-=dmg2;b->active=0;hit=1;
                    g->player.invulnerabilityTime=0.6f;
                    spawnParticles(g,g->player.x,g->player.y,8,COLOR_BLOOD);playSoundHit();
                    if(g->player.health<=0)g->state=STATE_GAME_OVER;}}}
    }
}

/* ═══════════════════════════ IA ENEMIGOS ═══════════════════════════ */
static int hasLOS(Game* g,float x1,float y1,float x2,float y2){
    float dx=x2-x1,dy=y2-y1,d=sqrtf(dx*dx+dy*dy);if(d<1)return 1;
    float nx=dx/d,ny=dy/d;
    for(float t=10;t<d;t+=10)if(checkCollision(g,x1+nx*t,y1+ny*t))return 0;
    return 1;
}

static void updateEnemies(Game* g){
    /* FASE 1: Compartir alertas */
    for(int i=0;i<g->enemyCount;i++){
        Enemy* ei=&g->enemies[i];if(!ei->active)continue;
        float di=vec_dist(ei->x,ei->y,g->player.x,g->player.y);
        int iSees=di<ei->alertDistance&&hasLOS(g,ei->x,ei->y,g->player.x,g->player.y);
        if(iSees){
            for(int j=0;j<g->enemyCount;j++){
                if(i==j)continue;
                Enemy* ej=&g->enemies[j];if(!ej->active)continue;
                float dij=vec_dist(ei->x,ei->y,ej->x,ej->y);
                if(dij<300.0f&&ej->aiState==AI_PATROL){
                    ej->aiState=(ej->squadRole==1||ej->squadRole==2)?AI_FLANK:AI_CHASE;
                    ej->aiTimer=1.5f;ej->alertedBy=i;
                }
            }
        }
    }

    /* FASE 2: Actualizar cada enemigo */
    for(int i=0;i<g->enemyCount;i++){
        Enemy* e=&g->enemies[i];if(!e->active)continue;
        float dist=vec_dist(e->x,e->y,g->player.x,g->player.y);
        int canSee=dist<e->alertDistance&&hasLOS(g,e->x,e->y,g->player.x,g->player.y);
        float toPlayerAngle=atan2f(g->player.y-e->y,g->player.x-e->x);

        e->aiTimer-=g->deltaTime;
        e->coordTimer-=g->deltaTime;

        if(canSee){
            if(dist<120.0f&&e->aiState!=AI_RETREAT){
                e->aiState=AI_RETREAT;e->retreatTimer=1.2f;
            } else if(e->aiTimer<=0){
                int rr=rand()%100;
                if(e->squadRole==0){
                    if(rr<40){e->aiState=AI_SHOOT;e->aiTimer=1.5f;e->burstCount=3+rand()%2;e->burstTimer=0;}
                    else if(rr<70){e->aiState=AI_CHASE;e->aiTimer=0.8f;}
                    else{e->aiState=AI_STRAFE;e->aiTimer=1.0f;e->strafeDir=(rand()%2)?1.f:-1.f;}
                } else if(e->squadRole==1||e->squadRole==2){
                    if(rr<50){e->aiState=AI_FLANK;e->aiTimer=1.2f;}
                    else if(rr<75){e->aiState=AI_SHOOT;e->aiTimer=1.0f;e->burstCount=2;e->burstTimer=0;}
                    else{e->aiState=AI_STRAFE;e->aiTimer=0.8f;e->strafeDir=(e->squadRole==1)?1.f:-1.f;}
                } else {
                    if(rr<35){e->aiState=AI_PINCER;e->aiTimer=1.5f;}
                    else if(rr<60){e->aiState=AI_SHOOT;e->aiTimer=1.2f;e->burstCount=2;e->burstTimer=0;}
                    else{e->aiState=AI_CHASE;e->aiTimer=0.7f;}
                }
            }
        } else if(!canSee&&e->aiTimer<=0&&e->aiState!=AI_PATROL){
            e->aiState=AI_PATROL;e->aiTimer=3.0f;e->alertedBy=-1;
        }

        float moveX=0,moveY=0;
        switch(e->aiState){
            case AI_PATROL:{
                e->moveTimer+=g->deltaTime;
                if(e->moveTimer>2.5f){e->angle=((float)rand()/RAND_MAX)*2*(float)M_PI;e->moveTimer=0;}
                moveX=cosf(e->angle)*e->speed*0.5f;moveY=sinf(e->angle)*e->speed*0.5f;
                e->walkCycle+=g->deltaTime*2.0f;break;}
            case AI_CHASE:{
                e->angle=toPlayerAngle;
                moveX=cosf(e->angle)*e->speed;moveY=sinf(e->angle)*e->speed;
                e->walkCycle+=g->deltaTime*4.0f;break;}
            case AI_STRAFE:{
                e->angle=toPlayerAngle;
                float perpAngle=toPlayerAngle+(float)M_PI/2*e->strafeDir;
                moveX=cosf(perpAngle)*e->speed*0.9f;moveY=sinf(perpAngle)*e->speed*0.9f;
                e->walkCycle+=g->deltaTime*3.5f;
                e->shootTimer+=g->deltaTime;
                if(e->shootTimer>1.8f){
                    float sp=((float)(rand()%100)/100.f-0.5f)*0.12f;
                    shootBullet(g,e->x,e->y,e->angle+sp,0,8,8+(g->level-1)*2);
                    e->shootTimer=0;}break;}
            case AI_RETREAT:{
                float awayAngle=toPlayerAngle+(float)M_PI;
                moveX=cosf(awayAngle)*e->speed*1.1f;moveY=sinf(awayAngle)*e->speed*1.1f;
                e->walkCycle+=g->deltaTime*4.0f;
                e->retreatTimer-=g->deltaTime;
                e->angle=toPlayerAngle;
                e->shootTimer+=g->deltaTime;
                if(e->shootTimer>1.0f){
                    float sp=((float)(rand()%100)/100.f-0.5f)*0.18f;
                    shootBullet(g,e->x,e->y,toPlayerAngle+sp,0,8,8+(g->level-1)*2);
                    e->shootTimer=0;}
                if(e->retreatTimer<=0){e->aiState=AI_STRAFE;e->aiTimer=1.0f;e->strafeDir=(rand()%2)?1.f:-1.f;}
                break;}
            case AI_SHOOT:{
                e->angle=toPlayerAngle;
                e->burstTimer-=g->deltaTime;
                if(e->burstTimer<=0&&e->burstCount>0){
                    float sp=((float)(rand()%100)/100.f-0.5f)*0.10f;
                    shootBullet(g,e->x,e->y,e->angle+sp,0,8,8+(g->level-1)*2);
                    e->burstCount--;e->burstTimer=0.18f;}
                float dodge=sinf(g->gameTime*8+i)*e->speed*0.3f;
                moveX=cosf(e->angle+(float)M_PI/2)*dodge;
                moveY=sinf(e->angle+(float)M_PI/2)*dodge;break;}
            case AI_FLANK:{
                e->angle=toPlayerAngle;
                float flankOff=(e->squadRole==1)?(float)M_PI/3:-(float)M_PI/3;
                float targetAngle=toPlayerAngle+flankOff;
                float approachDist=200.0f;
                float tx=g->player.x+cosf(targetAngle+(float)M_PI)*approachDist;
                float ty=g->player.y+sinf(targetAngle+(float)M_PI)*approachDist;
                float toTargetA=atan2f(ty-e->y,tx-e->x);
                moveX=cosf(toTargetA)*e->speed*1.1f;moveY=sinf(toTargetA)*e->speed*1.1f;
                e->walkCycle+=g->deltaTime*4.0f;
                e->shootTimer+=g->deltaTime;
                if(e->shootTimer>2.0f&&canSee){
                    float sp=((float)(rand()%100)/100.f-0.5f)*0.15f;
                    shootBullet(g,e->x,e->y,toPlayerAngle+sp,0,8,8+(g->level-1)*2);
                    e->shootTimer=0;}break;}
            case AI_PINCER:{
                float lx=g->player.x,ly=g->player.y;
                for(int j=0;j<g->enemyCount;j++){
                    if(j==i||!g->enemies[j].active||g->enemies[j].squadRole!=0)continue;
                    if(vec_dist(g->enemies[j].x,g->enemies[j].y,e->x,e->y)<400){
                        lx=g->enemies[j].x;ly=g->enemies[j].y;break;}
                }
                float leaderAngle=atan2f(ly-g->player.y,lx-g->player.x);
                float pincerAngle=leaderAngle+(float)M_PI;
                float tx2=g->player.x+cosf(pincerAngle)*180.0f;
                float ty2=g->player.y+sinf(pincerAngle)*180.0f;
                float toTA=atan2f(ty2-e->y,tx2-e->x);
                moveX=cosf(toTA)*e->speed*1.2f;moveY=sinf(toTA)*e->speed*1.2f;
                e->angle=toPlayerAngle;
                e->walkCycle+=g->deltaTime*4.0f;
                e->shootTimer+=g->deltaTime;
                if(e->shootTimer>1.5f&&canSee){
                    float sp=((float)(rand()%100)/100.f-0.5f)*0.12f;
                    shootBullet(g,e->x,e->y,toPlayerAngle+sp,0,8,8+(g->level-1)*2);
                    e->shootTimer=0;}break;}
        }

        /* Separacion entre enemigos */
        for(int j=0;j<g->enemyCount;j++){
            if(j==i||!g->enemies[j].active)continue;
            float dij=vec_dist(e->x,e->y,g->enemies[j].x,g->enemies[j].y);
            if(dij<ENEMY_RADIUS*2.5f&&dij>0.1f){
                float pushA=atan2f(e->y-g->enemies[j].y,e->x-g->enemies[j].x);
                float push=(ENEMY_RADIUS*2.5f-dij)/(ENEMY_RADIUS*2.5f)*e->speed*0.5f;
                moveX+=cosf(pushA)*push;moveY+=sinf(pushA)*push;
            }
        }

        /* FIX v15: Movimiento enemigo - colision con 4 esquinas del AABB
           Nunca permite que el enemigo entre en una pared */
        if(moveX!=0||moveY!=0){
            float nx2=e->x+moveX, ny2=e->y+moveY;
            /* Intentar movimiento completo */
            if(!checkCollisionR(g,nx2,ny2,ENEMY_RADIUS)){
                e->x=nx2; e->y=ny2;
                e->lastValidX=nx2; e->lastValidY=ny2;
                e->stuckTimer=0;
            } else {
                /* Solo X */
                float nx3=e->x+moveX, ny3=e->y;
                if(!checkCollisionR(g,nx3,ny3,ENEMY_RADIUS)){
                    e->x=nx3;
                    e->lastValidX=nx3;
                    e->stuckTimer=0;
                } else {
                    /* Solo Y */
                    float nx4=e->x, ny4=e->y+moveY;
                    if(!checkCollisionR(g,nx4,ny4,ENEMY_RADIUS)){
                        e->y=ny4;
                        e->lastValidY=ny4;
                        e->stuckTimer=0;
                    } else {
                        /* Completamente bloqueado: cambiar angulo */
                        e->stuckTimer+=g->deltaTime;
                        if(e->stuckTimer>0.5f){
                            e->angle+=1.2f+((float)rand()/RAND_MAX)*1.8f;
                            e->stuckTimer=0;
                        }
                    }
                }
            }
            /* GARANTIA FINAL: si de algún modo está en una pared, volver a última posición válida */
            if(checkCollisionR(g,e->x,e->y,ENEMY_RADIUS-2.0f)){
                e->x=e->lastValidX;
                e->y=e->lastValidY;
            }
        }
    }
}

/* ═══════════════════════════ ARMA ═══════════════════════════ */
static void renderWeapon(Game* g){
    SDL_Renderer* r=g->renderer;
    WeaponType wt=g->player.currentWeapon;
    float bobX=sinf(g->player.weaponBob)*18.0f,bobY=fabsf(sinf(g->player.weaponBob))*12.0f;
    float swingY=g->player.weaponSwing*40.0f;
    int bx=(int)(SCREEN_WIDTH/2-100+bobX),by=(int)(SCREEN_HEIGHT-280+bobY+swingY);
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,0,0,0,80);SDL_Rect bgP={bx-20,by-10,240,270};SDL_RenderFillRect(r,&bgP);

    /* Manos del azteca sosteniendo el arma */
    /* Mano izquierda */
    Uint8 skinR=195,skinG=155,skinB=110;
    /* Brazo izquierdo */
    SDL_SetRenderDrawColor(r,skinR,skinG,skinB,255);
    SDL_Rect armL={bx+20,(int)(by+200+bobY),28,65};SDL_RenderFillRect(r,&armL);
    /* Mano izquierda (puño) */
    SDL_SetRenderDrawColor(r,(Uint8)(skinR-15),(Uint8)(skinG-15),(Uint8)(skinB-15),255);
    SDL_Rect handL={bx+16,(int)(by+258+bobY),36,28};SDL_RenderFillRect(r,&handL);
    /* Nudillos izquierdos */
    SDL_SetRenderDrawColor(r,(Uint8)(skinR+20),(Uint8)(skinG+15),(Uint8)(skinB+10),255);
    for(int k=0;k<4;k++){SDL_Rect kn={bx+18+k*8,(int)(by+258+bobY),6,8};SDL_RenderFillRect(r,&kn);}
    /* Brazalete izquierdo */
    SDL_SetRenderDrawColor(r,180,140,0,255);
    SDL_Rect bracL={bx+14,(int)(by+252+bobY),42,8};SDL_RenderFillRect(r,&bracL);

    /* Brazo derecho */
    SDL_SetRenderDrawColor(r,skinR,skinG,skinB,255);
    SDL_Rect armR={bx+158,(int)(by+200+bobY),28,65};SDL_RenderFillRect(r,&armR);
    /* Mano derecha */
    SDL_SetRenderDrawColor(r,(Uint8)(skinR-15),(Uint8)(skinG-15),(Uint8)(skinB-15),255);
    SDL_Rect handR2={bx+152,(int)(by+258+bobY),36,28};SDL_RenderFillRect(r,&handR2);
    /* Nudillos derechos */
    SDL_SetRenderDrawColor(r,(Uint8)(skinR+20),(Uint8)(skinG+15),(Uint8)(skinB+10),255);
    for(int k=0;k<4;k++){SDL_Rect kn={bx+154+k*8,(int)(by+258+bobY),6,8};SDL_RenderFillRect(r,&kn);}
    /* Brazalete derecho */
    SDL_SetRenderDrawColor(r,180,140,0,255);
    SDL_Rect bracR={bx+148,(int)(by+252+bobY),42,8};SDL_RenderFillRect(r,&bracR);

    switch(wt){
        case WEAPON_MACUAHUITL:{
            SDL_SetRenderDrawColor(r,120,70,25,255);SDL_Rect h={bx+75,by+120,24,130};SDL_RenderFillRect(r,&h);
            SDL_SetRenderDrawColor(r,15,15,30,255);SDL_Rect bl={bx+60,by,50,130};SDL_RenderFillRect(r,&bl);
            SDL_SetRenderDrawColor(r,50,50,90,255);SDL_Rect s1={bx+65,by+5,15,110};SDL_RenderFillRect(r,&s1);
            SDL_SetRenderDrawColor(r,200,200,240,255);
            for(int t=0;t<5;t++){SDL_Rect t1={bx+58,by+10+t*22,5,12},t2={bx+107,by+10+t*22,5,12};
                SDL_RenderFillRect(r,&t1);SDL_RenderFillRect(r,&t2);}
            SDL_SetRenderDrawColor(r,0,180,110,255);SDL_Rect gd={bx+56,by+115,58,18};SDL_RenderFillRect(r,&gd);
            SDL_SetRenderDrawColor(r,220,30,30,255);
            SDL_Rect g1={bx+74,by+20,12,12},g2={bx+74,by+60,12,12},g3={bx+74,by+100,12,12};
            SDL_RenderFillRect(r,&g1);SDL_RenderFillRect(r,&g2);SDL_RenderFillRect(r,&g3);break;}
        case WEAPON_ATLATL:{
            SDL_SetRenderDrawColor(r,150,100,50,255);SDL_Rect bd={bx+70,by+80,28,160};SDL_RenderFillRect(r,&bd);
            SDL_SetRenderDrawColor(r,220,200,120,255);SDL_Rect dt={bx+83,by-10,10,80};SDL_RenderFillRect(r,&dt);
            SDL_SetRenderDrawColor(r,180,190,210,255);SDL_Rect tp={bx+80,by-28,16,22};SDL_RenderFillRect(r,&tp);
            SDL_SetRenderDrawColor(r,220,40,40,255);SDL_Rect f1={bx+68,by+60,16,28},f3={bx+68,by+105,16,28};
            SDL_RenderFillRect(r,&f1);SDL_RenderFillRect(r,&f3);
            SDL_SetRenderDrawColor(r,40,100,220,255);SDL_Rect f2={bx+96,by+75,16,28},f4={bx+96,by+120,16,28};
            SDL_RenderFillRect(r,&f2);SDL_RenderFillRect(r,&f4);break;}
        case WEAPON_BOW:{
            SDL_SetRenderDrawColor(r,130,80,30,255);
            int arcS[]={30,22,16,12,10,12,16,22,30};
            for(int seg=0;seg<9;seg++){SDL_Rect bs={bx+arcS[seg],by+10+seg*28,20,32};SDL_RenderFillRect(r,&bs);}
            SDL_SetRenderDrawColor(r,230,220,190,255);
            SDL_RenderDrawLine(r,bx+50,by+10,bx+50,by+262);
            SDL_SetRenderDrawColor(r,180,190,210,255);SDL_Rect at={bx+44,by+24,16,20};SDL_RenderFillRect(r,&at);
            SDL_SetRenderDrawColor(r,220,30,30,255);SDL_Rect pf1={bx+42,by+190,8,30};SDL_RenderFillRect(r,&pf1);
            SDL_SetRenderDrawColor(r,255,215,0,255);SDL_Rect pf2={bx+55,by+190,8,30};SDL_RenderFillRect(r,&pf2);break;}
        default:break;}
    SDL_SetRenderDrawColor(r,40,30,10,220);SDL_Rect np={bx-10,by+250,220,36};SDL_RenderFillRect(r,&np);
    SDL_SetRenderDrawColor(r,255,215,0,255);SDL_RenderDrawRect(r,&np);
    drawTextPro(r,fontSmall,weaponNames[wt],bx+12,by+260,255,215,0);
    drawTextPro(r,fontSmall,"[Q]",bx+172,by+260,180,180,100);
}

/* ═══════════════════════════ RENDER CONQUISTADOR ═══════════════════════════ */
static void drawEnemy3D(SDL_Renderer* r,Enemy* en,int drawX,int drawY,int iw,int ih,
                        float dist,float gameTime,int level){
    if(iw<4||ih<4)return;
    float br=1.0f/(1.0f+dist*0.003f); if(br<0.15f)br=0.15f;
    if(level==2)br*=0.75f;
    Uint8 skinR=(Uint8)(220*br),skinG=(Uint8)(185*br),skinB=(Uint8)(160*br);
    Uint8 armorR=(Uint8)(160*br),armorG=(Uint8)(165*br),armorB=(Uint8)(175*br);
    Uint8 armorDR=(Uint8)(100*br),armorDG=(Uint8)(105*br),armorDB=(Uint8)(115*br);
    Uint8 capeR=(Uint8)(180*br),capeG=(Uint8)(20*br),capeB=(Uint8)(20*br);
    Uint8 pantR=(Uint8)(160*br),pantG=(Uint8)(120*br),pantB=(Uint8)(70*br);
    Uint8 bootR=(Uint8)(40*br),bootG=(Uint8)(30*br),bootB=(Uint8)(25*br);
    Uint8 beardR=(Uint8)(80*br),beardG=(Uint8)(55*br),beardB=(Uint8)(35*br);
    int alert=(en->aiState!=AI_PATROL);
    float cy2=gameTime*4.0f+en->walkCycle;
    int moving=(en->aiState!=AI_SHOOT);
    int ty=drawY,bot=drawY+ih,totalH=ih;
    #define PY(frac) (ty+(int)((frac)*totalH))
    #define PX(frac) (drawX+(int)((frac)*iw))
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,0,0,0,90);
    int shW=iw*2/3,shH=iw/10+1,shCX=drawX+iw/2,shCY=bot;
    for(int sy=0;sy<shH;sy++){float t2=(float)sy/shH;int sw2=(int)(shW/2*sqrtf(1.0f-t2*t2));SDL_Rect sr={shCX-sw2,shCY-shH/2+sy,sw2*2,1};SDL_RenderFillRect(r,&sr);}
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
    int capeTop=PY(0.25f),capeBot=PY(0.82f),capeH=capeBot-capeTop,capeW=(int)(iw*0.80f);
    SDL_SetRenderDrawColor(r,capeR,capeG,capeB,255);
    SDL_Rect cape={PX(0.10f),capeTop,capeW,capeH};SDL_RenderFillRect(r,&cape);
    SDL_SetRenderDrawColor(r,(Uint8)(capeR>40?capeR-40:0),capeG,capeB,255);
    SDL_Rect ceL={PX(0.10f),capeTop,3,capeH};SDL_RenderFillRect(r,&ceL);
    SDL_Rect ceR2={PX(0.10f)+capeW-3,capeTop,3,capeH};SDL_RenderFillRect(r,&ceR2);
    int bootTop=PY(0.80f),bootH2=bot-bootTop;if(bootH2<2)bootH2=2;
    int bootW=(int)(iw*0.20f);if(bootW<2)bootW=2;
    float legSwingL=moving?(sinf(cy2)*0.10f):0.f,legSwingR=moving?(-sinf(cy2)*0.10f):0.f;
    int offL=(int)(legSwingL*(float)bootH2*0.5f),offR=(int)(legSwingR*(float)bootH2*0.5f);
    SDL_SetRenderDrawColor(r,bootR,bootG,bootB,255);
    SDL_Rect bL={PX(0.28f),bootTop+offL,bootW,bootH2-offL};SDL_RenderFillRect(r,&bL);
    SDL_Rect bR2={PX(0.52f),bootTop+offR,bootW,bootH2-offR};SDL_RenderFillRect(r,&bR2);
    int pantTop=PY(0.60f),pantBot=PY(0.82f),pantH=pantBot-pantTop,pantW=(int)(iw*0.58f);
    SDL_SetRenderDrawColor(r,pantR,pantG,pantB,255);
    SDL_Rect pant={PX(0.21f),pantTop,pantW,pantH};SDL_RenderFillRect(r,&pant);
    int torsoTop=PY(0.30f),torsoBot=PY(0.62f),torsoH=torsoBot-torsoTop,torsoW=(int)(iw*0.56f);
    SDL_SetRenderDrawColor(r,armorR,armorG,armorB,255);
    SDL_Rect torso={PX(0.22f),torsoTop,torsoW,torsoH};SDL_RenderFillRect(r,&torso);
    SDL_SetRenderDrawColor(r,armorDR,armorDG,armorDB,255);
    for(int band=1;band<5;band++){SDL_Rect br2={PX(0.22f),torsoTop+torsoH*band/5,torsoW,1};SDL_RenderFillRect(r,&br2);}
    SDL_SetRenderDrawColor(r,(Uint8)(armorR+30<255?armorR+30:255),(Uint8)(armorG+30<255?armorG+30:255),(Uint8)(armorB+30<255?armorB+30:255),255);
    SDL_Rect shine={PX(0.28f),torsoTop+3,(int)(torsoW*0.25f),torsoH/4};SDL_RenderFillRect(r,&shine);
    int shieldCX=PX(0.06f),shieldCY=PY(0.48f),shieldRad=(int)(iw*0.15f)+2;if(shieldRad<3)shieldRad=3;
    int aOffL=(int)(legSwingL*(float)totalH*0.06f);
    SDL_SetRenderDrawColor(r,(Uint8)(160*br),(Uint8)(130*br),(Uint8)(60*br),255);
    for(int row=-shieldRad;row<=shieldRad;row++){int ww=(int)sqrtf((float)(shieldRad*shieldRad-row*row));SDL_Rect sr={shieldCX-ww,shieldCY+row+aOffL,ww*2,1};SDL_RenderFillRect(r,&sr);}
    SDL_SetRenderDrawColor(r,(Uint8)(200*br),(Uint8)(20*br),(Uint8)(20*br),255);
    SDL_Rect sc1={shieldCX-shieldRad/2,shieldCY-shieldRad/4+aOffL,shieldRad,shieldRad/3};SDL_RenderFillRect(r,&sc1);
    SDL_Rect sc2={shieldCX-shieldRad/4,shieldCY-shieldRad/2+aOffL,shieldRad/3,shieldRad};SDL_RenderFillRect(r,&sc2);
    int armRX=PX(0.78f),armRTop=PY(0.32f),armRH=(int)(totalH*0.25f);if(armRH<2)armRH=2;
    int armRW=(int)(iw*0.13f);if(armRW<2)armRW=2;
    int aOffR=(int)(legSwingR*(float)totalH*0.06f);
    SDL_SetRenderDrawColor(r,armorR,armorG,armorB,255);
    SDL_Rect armRight={armRX,armRTop+aOffR,armRW,armRH};SDL_RenderFillRect(r,&armRight);
    SDL_SetRenderDrawColor(r,skinR,skinG,skinB,255);
    SDL_Rect handRe={armRX-1,armRTop+armRH+aOffR,armRW+2,armRW};SDL_RenderFillRect(r,&handRe);
    if(iw>10){
        if(alert){
            SDL_SetRenderDrawColor(r,(Uint8)(210*br),(Uint8)(215*br),(Uint8)(220*br),255);
            int swX=armRX+armRW/2,swTopY=armRTop+aOffR-(int)(totalH*0.20f),swBotY=armRTop+armRH/2+aOffR;
            SDL_RenderDrawLine(r,swX,swTopY,swX,swBotY);SDL_RenderDrawLine(r,swX+1,swTopY,swX+1,swBotY);
            SDL_SetRenderDrawColor(r,(Uint8)(180*br),(Uint8)(150*br),(Uint8)(40*br),255);
            SDL_Rect guard={swX-(armRW/2+2),swBotY-3,armRW+4,3};SDL_RenderFillRect(r,&guard);
        } else {
            SDL_SetRenderDrawColor(r,(Uint8)(60*br),(Uint8)(50*br),(Uint8)(40*br),255);
            int gX=armRX-armRW,gY=armRTop+armRH/2+aOffR;
            SDL_Rect gun={gX,gY,armRW*3+2,armRW/2+1};SDL_RenderFillRect(r,&gun);}}
    int gorgeTop=PY(0.26f),gorgeBot2=PY(0.33f),gorgeH=gorgeBot2-gorgeTop,gorgeW=(int)(iw*0.36f);if(gorgeW<3)gorgeW=3;
    SDL_SetRenderDrawColor(r,armorR,armorG,armorB,255);
    SDL_Rect gorge={PX(0.32f),gorgeTop,gorgeW,gorgeH};SDL_RenderFillRect(r,&gorge);
    int headTop=PY(0.13f),headBot=PY(0.27f),headH=headBot-headTop,headW=(int)(iw*0.48f);if(headW<4)headW=4;
    int headX=PX(0.26f);
    SDL_SetRenderDrawColor(r,skinR,skinG,skinB,255);
    SDL_Rect head={headX,headTop,headW,headH};SDL_RenderFillRect(r,&head);
    if(headW>=8&&headH>=6){
        int eyeY=headTop+headH/3,eyeW=(int)(headW*0.14f)+1,eyeH=(int)(headH*0.20f)+1;
        SDL_SetRenderDrawColor(r,(Uint8)(230*br),(Uint8)(230*br),(Uint8)(225*br),255);
        SDL_Rect eL={headX+headW/5,eyeY,eyeW,eyeH};SDL_RenderFillRect(r,&eL);
        SDL_Rect eR={headX+headW*3/5,eyeY,eyeW,eyeH};SDL_RenderFillRect(r,&eR);
        if(alert)SDL_SetRenderDrawColor(r,(Uint8)(200*br),(Uint8)(20*br),(Uint8)(20*br),255);
        else      SDL_SetRenderDrawColor(r,(Uint8)(50*br),(Uint8)(100*br),(Uint8)(200*br),255);
        SDL_Rect i1={headX+headW/5+eyeW/3,eyeY+1,eyeW/3+1,eyeH-2};SDL_RenderFillRect(r,&i1);
        SDL_Rect i2={headX+headW*3/5+eyeW/3,eyeY+1,eyeW/3+1,eyeH-2};SDL_RenderFillRect(r,&i2);
        int moustY=headTop+headH*6/10,moustW=(int)(headW*0.35f);if(moustW<2)moustW=2;
        SDL_SetRenderDrawColor(r,beardR,beardG,beardB,255);
        SDL_Rect moust={headX+headW/2-moustW/2,moustY,moustW,headH/7+1};SDL_RenderFillRect(r,&moust);
        int beardY=headTop+headH*7/10,beardW=(int)(headW*0.45f),beardH=(int)(headH*0.22f);
        if(beardW<3)beardW=3;if(beardH<1)beardH=1;
        SDL_Rect beard={headX+headW/2-beardW/2,beardY,beardW,beardH};SDL_RenderFillRect(r,&beard);}
    int helmTop=PY(0.00f),helmBot=PY(0.16f),helmH=helmBot-helmTop,helmW=(int)(iw*0.54f);if(helmW<4)helmW=4;
    int helmX=PX(0.23f);
    SDL_SetRenderDrawColor(r,armorR,armorG,armorB,255);
    SDL_Rect helm={helmX,helmTop+helmH/4,helmW,helmH*3/4};SDL_RenderFillRect(r,&helm);
    int crestTopX=helmX+helmW/2,crestW2=helmW/2;
    for(int cy3=helmTop;cy3<helmTop+helmH*3/4;cy3++){float ft=(float)(cy3-helmTop)/(helmH*3/4);int cw=(int)(crestW2*(1.0f-ft*0.7f));SDL_Rect cr={crestTopX-cw/2,cy3,cw,1};SDL_RenderFillRect(r,&cr);}
    SDL_SetRenderDrawColor(r,armorDR,armorDG,armorDB,255);
    SDL_Rect brim={helmX-2,helmBot-helmH/5,helmW+4,helmH/5};SDL_RenderFillRect(r,&brim);
    SDL_SetRenderDrawColor(r,(Uint8)(armorR+40<255?armorR+40:255),(Uint8)(armorG+40<255?armorG+40:255),(Uint8)(armorB+40<255?armorB+40:255),255);
    SDL_Rect hs={helmX+helmW/4,helmTop+helmH/4,helmW/4,helmH/3};SDL_RenderFillRect(r,&hs);
    if(dist<500){
        float hp=(float)en->health/(float)en->maxHealth;
        SDL_SetRenderDrawColor(r,60,0,0,255);SDL_Rect bgb={drawX,drawY-8,iw,4};SDL_RenderFillRect(r,&bgb);
        SDL_SetRenderDrawColor(r,(Uint8)((1-hp)*220),(Uint8)(hp*220),0,255);
        SDL_Rect hpb={drawX,drawY-8,(int)(iw*hp),4};SDL_RenderFillRect(r,&hpb);}
    if(dist<350&&en->aiState!=AI_PATROL){
        Uint8 roleR=255,roleG=255,roleB=0;
        if(en->aiState==AI_FLANK){roleR=255;roleG=100;roleB=0;}
        else if(en->aiState==AI_PINCER){roleR=255;roleG=0;roleB=200;}
        else if(en->aiState==AI_SHOOT){roleR=255;roleG=50;roleB=50;}
        SDL_SetRenderDrawColor(r,roleR,roleG,roleB,200);
        SDL_Rect dot={drawX+iw/2-3,drawY-15,6,6};SDL_RenderFillRect(r,&dot);}
    #undef PY
    #undef PX
}

/* ═══════════════════════════ RENDER 3D ═══════════════════════════ */
static void render3DView(Game* g){
    SDL_Renderer* r=g->renderer;
    float fov=FOV_DEG*(float)M_PI/180.0f,halfFov=fov/2.0f;
    float jumpOffset=g->player.z*80.0f;
    int horizon=(int)(SCREEN_HEIGHT/2+jumpOffset);

    genTexLava(g->gameTime);

    if(g->level==1){
        for(int y=0;y<SCREEN_HEIGHT;y++){
            Uint8 rr,gg,bb;
            if(y<horizon){
                float tt=(float)y/horizon;
                rr=(Uint8)(220-tt*80); gg=(Uint8)(210-tt*50); bb=(Uint8)(180+tt*75);
            } else { rr=120; gg=85; bb=45; }
            for(int x=0;x<SCREEN_WIDTH;x++) fbPut(x,y,rr,gg,bb);
        }
    } else {
        srand(12345);
        for(int y=0;y<SCREEN_HEIGHT;y++){
            Uint8 rr,gg,bb;
            if(y<horizon){
                if(y>horizon-30){Uint8 hg=(Uint8)(60+(horizon-y)*4);rr=hg;gg=10;bb=5;}
                else{rr=10;gg=5;bb=20;}
            } else {rr=50;gg=30;bb=20;}
            for(int x=0;x<SCREEN_WIDTH;x++) fbPut(x,y,rr,gg,bb);
        }
        for(int s=0;s<80;s++){
            int sx=rand()%SCREEN_WIDTH,sy=rand()%(horizon>0?horizon:1);
            fbPut(sx,sy,200,200,220);
        }
        srand((unsigned)SDL_GetTicks()/1000);
    }

    for(int x=0;x<SCREEN_WIDTH;x++){
        float ra=(g->player.angle-halfFov)+((float)x/SCREEN_WIDTH)*fov;
        RayHit hit=castRay(g,ra);
        float pw=hit.hit?hit.distance*cosf(ra-g->player.angle):900.0f;
        zBuffer[x]=pw;
        if(!hit.hit)continue;
        float wh=(TILE_SIZE/pw)*600.0f;
        int wT=(int)(horizon-wh/2);
        int wB=(int)(horizon+wh/2);
        float brightness=1.0f/(1.0f+pw*0.004f);
        if(g->level==2)brightness*=0.65f;
        if(hit.side)brightness*=0.65f;
        if(brightness<0.08f)brightness=0.08f;
        float fogStart=(g->level==1)?300.0f:200.0f,fogEnd=(g->level==1)?700.0f:500.0f;
        float fogF=(pw-fogStart)/(fogEnd-fogStart);
        if(fogF>1.0f)fogF=1.0f; if(fogF<0.0f)fogF=0.0f;
        Uint8 fogR=g->level==1?180:30,fogG2=g->level==1?160:10,fogB2=g->level==1?120:40;
        int texIdx=tileToTex(hit.tileType);
        int texX=(int)(hit.wallX*TEX_SIZE);
        if(texX<0)texX=0; if(texX>=TEX_SIZE)texX=TEX_SIZE-1;
        int clampT=(wT<0)?0:wT;
        int clampB=(wB>=SCREEN_HEIGHT)?SCREEN_HEIGHT-1:wB;
        int wallH=wB-wT; if(wallH<1)wallH=1;
        float texStep=(float)TEX_SIZE/wallH;
        float texPos=(clampT-wT)*texStep;
        for(int y=clampT;y<=clampB;y++,texPos+=texStep){
            int texY=(int)texPos;
            if(texY<0)texY=0; if(texY>=TEX_SIZE)texY=TEX_SIZE-1;
            TexPixel p=textures[texIdx][texY*TEX_SIZE+texX];
            Uint8 fr,fg,fb;
            if(fogF>0.0f){
                float nf=1.0f-fogF*0.78f;
                fr=(Uint8)(p.r*brightness*nf+fogR*fogF*0.78f);
                fg=(Uint8)(p.g*brightness*nf+fogG2*fogF*0.78f);
                fb=(Uint8)(p.b*brightness*nf+fogB2*fogF*0.78f);
            } else {
                fr=(Uint8)(p.r*brightness);
                fg=(Uint8)(p.g*brightness);
                fb=(Uint8)(p.b*brightness);
            }
            fbPut(x,y,fr,fg,fb);
        }
    }
    /* Vuelca TODO el framebuffer en UNA llamada SDL */
    fbFlush(r);

    typedef struct{float dist;int type,idx;}SE;
    SE sprites[MAX_ENEMIES+MAX_COINS+MAX_HEARTS+MAX_AMMO_DROPS];
    int nS=0;
    for(int i=0;i<g->enemyCount;i++)if(g->enemies[i].active)
        sprites[nS++]=(SE){vec_dist(g->enemies[i].x,g->enemies[i].y,g->player.x,g->player.y),0,i};
    for(int i=0;i<MAX_COINS;i++)if(g->coins[i].active)
        sprites[nS++]=(SE){vec_dist(g->coins[i].x,g->coins[i].y,g->player.x,g->player.y),1,i};
    for(int i=0;i<MAX_HEARTS;i++)if(g->hearts[i].active)
        sprites[nS++]=(SE){vec_dist(g->hearts[i].x,g->hearts[i].y,g->player.x,g->player.y),2,i};
    for(int i=0;i<MAX_AMMO_DROPS;i++)if(g->ammoDrops[i].active)
        sprites[nS++]=(SE){vec_dist(g->ammoDrops[i].x,g->ammoDrops[i].y,g->player.x,g->player.y),3,i};
    for(int i=0;i<nS-1;i++)for(int j=i+1;j<nS;j++)
        if(sprites[j].dist>sprites[i].dist){SE tmp=sprites[i];sprites[i]=sprites[j];sprites[j]=tmp;}

    for(int si=0;si<nS;si++){
        float wx,wy;int isE=0,isH=0,isA=0,eidx=0,hidx=0,cidx=0,aidx=0;
        if(sprites[si].type==0){isE=1;eidx=sprites[si].idx;wx=g->enemies[eidx].x;wy=g->enemies[eidx].y;}
        else if(sprites[si].type==1){cidx=sprites[si].idx;wx=g->coins[cidx].x;wy=g->coins[cidx].y;}
        else if(sprites[si].type==2){isH=1;hidx=sprites[si].idx;wx=g->hearts[hidx].x;wy=g->hearts[hidx].y;}
        else{isA=1;aidx=sprites[si].idx;wx=g->ammoDrops[aidx].x;wy=g->ammoDrops[aidx].y;}
        float dx=wx-g->player.x,dy=wy-g->player.y,dist=sqrtf(dx*dx+dy*dy);
        if(dist<1)continue;
        float angle=atan2f(dy,dx)-g->player.angle;
        while(angle<-(float)M_PI)angle+=2*(float)M_PI;
        while(angle>(float)M_PI)angle-=2*(float)M_PI;
        if(fabsf(angle)>fov/1.8f)continue;
        float scx=(angle/fov+0.5f)*SCREEN_WIDTH;
        float sh=(TILE_SIZE/dist)*600.0f,sw=sh;
        int groundLine=(int)(SCREEN_HEIGHT/2+jumpOffset+sh*0.5f);
        int drawY=groundLine-(int)sh;

        if(isE){
            Enemy* en=&g->enemies[eidx];
            int drawX=(int)(scx-sw/2),iw=(int)sw,ih=(int)sh;
            if(iw<1)iw=1;if(ih<1)ih=1;
            int anyVis=0;
            for(int col=0;col<iw;col++){int sc=drawX+col;if(sc>=0&&sc<SCREEN_WIDTH&&dist<zBuffer[sc]){anyVis=1;break;}}
            if(!anyVis)continue;
            int colStart=0,colEnd=iw;
            while(colStart<iw){int sc=drawX+colStart;if(sc>=0&&sc<SCREEN_WIDTH&&dist<zBuffer[sc])break;colStart++;}
            while(colEnd>colStart){int sc=drawX+colEnd-1;if(sc>=0&&sc<SCREEN_WIDTH&&dist<zBuffer[sc])break;colEnd--;}
            if(colEnd<=colStart)continue;
            SDL_Rect clip={drawX+colStart,0,colEnd-colStart,SCREEN_HEIGHT};
            SDL_RenderSetClipRect(r,&clip);
            drawEnemy3D(r,en,drawX,drawY,iw,ih,dist,g->gameTime,g->level);
            SDL_RenderSetClipRect(r,NULL);
        } else if(!isH&&!isA){
            Coin* c=&g->coins[cidx];float bob=sinf(g->gameTime*3+c->bobOffset)*5;
            int cx2=(int)scx,cy3=(int)(SCREEN_HEIGHT/2+(int)bob+jumpOffset);
            int csz=(int)(sw*0.85f);if(csz<4)csz=4;
            int vis=0;for(int col=cx2-csz/2;col<cx2+csz/2&&!vis;col++)if(col>=0&&col<SCREEN_WIDTH&&dist<zBuffer[col])vis=1;
            if(vis){
                float rot=cosf(g->gameTime*2.5f+c->bobOffset);
                int visW=(int)(csz*fabsf(rot));if(visW<4)visW=4;
                Uint8 alpha=(Uint8)(220.0f/(1.0f+dist*0.0015f));if(alpha<60)alpha=60;
                if(texSprite_moneda){
                    SDL_SetTextureAlphaMod(texSprite_moneda,alpha);
                    SDL_Rect dst={cx2-visW/2,(int)(cy3-csz/2+bob),visW,csz};
                    SDL_RenderCopy(r,texSprite_moneda,NULL,&dst);
                    SDL_SetTextureAlphaMod(texSprite_moneda,255);
                } else {
                    int drawX2=(int)(scx-sw/2),iw2=(int)sw;if(iw2<1)iw2=1;
                    for(int col=0;col<iw2;col++){int sc=drawX2+col;if(sc<0||sc>=SCREEN_WIDTH||dist>=zBuffer[sc])continue;
                        SDL_SetRenderDrawColor(r,255,215,0,255);SDL_RenderDrawLine(r,sc,(int)(drawY+bob),sc,(int)(drawY+sh+bob));}
                }
            }
        } else if(isH){
            Heart* h=&g->hearts[hidx];float bob=sinf(g->gameTime*2.5f+h->bobOffset)*6;
            int cx2=(int)scx,cy3=(int)(SCREEN_HEIGHT/2+(int)bob+jumpOffset);int hsz=(int)(sw*0.6f);if(hsz<4)hsz=4;
            int vis=0;for(int col=cx2-hsz/2;col<cx2+hsz/2&&!vis;col++)if(col>=0&&col<SCREEN_WIDTH&&dist<zBuffer[col])vis=1;
            if(vis){
                Uint8 alpha=(Uint8)(255.0f/(1.0f+dist*0.002f));if(alpha<80)alpha=80;
                if(texSprite_corazon)drawSpriteBright(r,texSprite_corazon,cx2,cy3,hsz,alpha);
                else drawHeart(r,cx2,cy3,hsz,220,30,30);
            }
        } else {
            AmmoDrop* a=&g->ammoDrops[aidx];float bob=sinf(g->gameTime*3.5f+a->bobOffset)*5;
            int cx2=(int)scx,cy3=(int)(SCREEN_HEIGHT/2+(int)bob+jumpOffset);int asz=(int)(sw*0.75f);if(asz<4)asz=4;
            int vis=0;for(int col=cx2-asz/2;col<cx2+asz/2&&!vis;col++)if(col>=0&&col<SCREEN_WIDTH&&dist<zBuffer[col])vis=1;
            if(vis){
                Uint8 alpha=(Uint8)(230.0f/(1.0f+dist*0.002f));if(alpha<70)alpha=70;
                float pulse=0.7f+0.3f*sinf(g->gameTime*4.0f+a->bobOffset);
                Uint8 aa=(Uint8)(alpha*pulse);
                if(texSprite_municion){
                    SDL_SetTextureAlphaMod(texSprite_municion,aa);
                    SDL_Rect dst={cx2-asz/2,(int)(cy3-asz/3+bob),asz,asz*2/3};
                    SDL_RenderCopy(r,texSprite_municion,NULL,&dst);
                    SDL_SetTextureAlphaMod(texSprite_municion,255);
                    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
                    SDL_SetRenderDrawColor(r,80,200,255,(Uint8)(60*pulse));
                    SDL_Rect hl={cx2-asz/2-4,(int)(cy3-asz/3+bob)-4,asz+8,asz*2/3+8};SDL_RenderDrawRect(r,&hl);
                    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
                } else {
                    drawAmmoIcon(r,cx2,cy3,asz);
                    SDL_SetRenderDrawColor(r,80,200,255,80);SDL_Rect hl={cx2-asz/2-3,cy3-asz/2-3,asz+6,asz+6};SDL_RenderDrawRect(r,&hl);
                }
            }
        }
    }

    /* Jefe final */
    if(g->level==3 && g->bossActive){
        float bx=g->bossX,by=g->bossY;
        float dx2=bx-g->player.x,dy2=by-g->player.y;
        float bdist=sqrtf(dx2*dx2+dy2*dy2); if(bdist<1)bdist=1;
        float bangle=atan2f(dy2,dx2)-g->player.angle;
        while(bangle<-(float)M_PI)bangle+=2*(float)M_PI;
        while(bangle>(float)M_PI)bangle-=2*(float)M_PI;
        if(fabsf(bangle)<fov/1.5f){
            float bscx=(bangle/fov+0.5f)*SCREEN_WIDTH;
            float bsh=(TILE_SIZE*2.5f/bdist)*600.0f;
            float bsw=bsh*1.2f;
            int bgroundLine=(int)(SCREEN_HEIGHT/2+jumpOffset+bsh*0.5f);
            int bdrawY=bgroundLine-(int)bsh;
            int bdrawX=(int)(bscx-bsw/2),biw=(int)bsw,bih=(int)bsh;
            if(biw<4)biw=4; if(bih<4)bih=4;
            int bVis=0;
            for(int col=0;col<biw;col++){int sc=bdrawX+col;if(sc>=0&&sc<SCREEN_WIDTH&&bdist<zBuffer[sc]){bVis=1;break;}}
            if(bVis){
                float bbr=1.0f/(1.0f+bdist*0.002f); if(bbr<0.2f)bbr=0.2f;
                Uint8 ar=(Uint8)((g->bossPhase==2?180:100)*bbr);
                Uint8 ag=(Uint8)((g->bossPhase==2?20:100)*bbr);
                Uint8 ab=(Uint8)(100*bbr);
                int colStart=0,colEnd=biw;
                while(colStart<biw){int sc=bdrawX+colStart;if(sc>=0&&sc<SCREEN_WIDTH&&bdist<zBuffer[sc])break;colStart++;}
                while(colEnd>colStart){int sc=bdrawX+colEnd-1;if(sc>=0&&sc<SCREEN_WIDTH&&bdist<zBuffer[sc])break;colEnd--;}
                SDL_Rect clip2={bdrawX+colStart,0,colEnd-colStart,SCREEN_HEIGHT};
                SDL_RenderSetClipRect(r,&clip2);
                SDL_SetRenderDrawColor(r,ar,ag,ab,255);
                SDL_Rect torso={bdrawX+biw/4,bdrawY+bih/4,biw/2,bih/2};SDL_RenderFillRect(r,&torso);
                SDL_SetRenderDrawColor(r,(Uint8)(60*bbr),(Uint8)(60*bbr),(Uint8)(80*bbr),255);
                SDL_Rect head={bdrawX+biw*3/8,bdrawY,biw/4,bih/4};SDL_RenderFillRect(r,&head);
                SDL_SetRenderDrawColor(r,255,0,0,255);
                SDL_Rect eye1={bdrawX+biw*3/8+biw/16,bdrawY+bih/8,biw/12,bih/12};SDL_RenderFillRect(r,&eye1);
                SDL_Rect eye2={bdrawX+biw*3/8+biw*5/16,bdrawY+bih/8,biw/12,bih/12};SDL_RenderFillRect(r,&eye2);
                SDL_SetRenderDrawColor(r,(Uint8)(160*bbr),(Uint8)(10*bbr),(Uint8)(10*bbr),255);
                SDL_Rect cape={bdrawX+biw/5,bdrawY+bih/4,biw*3/5,bih*5/8};SDL_RenderFillRect(r,&cape);
                SDL_SetRenderDrawColor(r,ar,ag,ab,255);
                SDL_Rect legL={bdrawX+biw/4,bdrawY+bih*3/4,biw/5,bih/4};SDL_RenderFillRect(r,&legL);
                SDL_Rect legR={bdrawX+biw/2,bdrawY+bih*3/4,biw/5,bih/4};SDL_RenderFillRect(r,&legR);
                SDL_SetRenderDrawColor(r,(Uint8)(200*bbr),(Uint8)(200*bbr),(Uint8)(220*bbr),255);
                SDL_RenderDrawLine(r,bdrawX+biw*3/4,bdrawY,bdrawX+biw*3/4,bdrawY+bih*2/3);
                SDL_RenderDrawLine(r,bdrawX+biw*3/4+1,bdrawY,bdrawX+biw*3/4+1,bdrawY+bih*2/3);
                if(g->bossPhase==2){
                    float pulse=0.6f+0.4f*sinf(g->gameTime*8);
                    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
                    SDL_SetRenderDrawColor(r,255,50,0,(Uint8)(80*pulse));
                    SDL_Rect halo={bdrawX,bdrawY,biw,bih};SDL_RenderDrawRect(r,&halo);
                    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
                }
                SDL_RenderSetClipRect(r,NULL);
                float bhpPct=(float)g->bossHP/g->bossMaxHP;
                SDL_SetRenderDrawColor(r,60,0,0,255);SDL_Rect bbg={SCREEN_WIDTH/2-200,SCREEN_HEIGHT-150,400,16};SDL_RenderFillRect(r,&bbg);
                SDL_SetRenderDrawColor(r,(Uint8)(220*(1-bhpPct)),(Uint8)(220*bhpPct),0,255);
                SDL_Rect bbh={SCREEN_WIDTH/2-200,SCREEN_HEIGHT-150,(int)(400*bhpPct),16};SDL_RenderFillRect(r,&bbh);
                SDL_SetRenderDrawColor(r,255,215,0,255);SDL_RenderDrawRect(r,&bbg);
                const char* bname=(g->bossPhase==2)?"HERNÁN CORTÉS [FASE 2]":"HERNÁN CORTÉS [JEFE]";
                drawTextPro(r,fontSmall,bname,SCREEN_WIDTH/2-160,SCREEN_HEIGHT-170,255,100,0);
            }
        }
    }

    /* Mira */
    SDL_SetRenderDrawColor(r,255,255,255,220);
    int cxm=SCREEN_WIDTH/2,cym=SCREEN_HEIGHT/2;
    SDL_RenderDrawLine(r,cxm-14,cym,cxm+14,cym);SDL_RenderDrawLine(r,cxm,cym-14,cxm,cym+14);
    SDL_SetRenderDrawColor(r,255,255,255,100);
    SDL_RenderDrawPoint(r,cxm,cym);
}

/* ═══════════════════════════ HUD ═══════════════════════════ */
static void renderHUD(Game* g){
    SDL_Renderer* r=g->renderer;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,15,15,15,220);SDL_Rect p={0,SCREEN_HEIGHT-110,SCREEN_WIDTH,110};SDL_RenderFillRect(r,&p);
    SDL_SetRenderDrawColor(r,180,140,0,255);SDL_Rect hl2={0,SCREEN_HEIGHT-110,SCREEN_WIDTH,2};SDL_RenderFillRect(r,&hl2);
    int hpW=(g->player.health*300)/g->player.maxHealth;
    SDL_SetRenderDrawColor(r,60,0,0,255);SDL_Rect hb={20,SCREEN_HEIGHT-90,300,28};SDL_RenderFillRect(r,&hb);
    Uint8 hc=(Uint8)(200.0f*(float)g->player.health/g->player.maxHealth);
    SDL_SetRenderDrawColor(r,(Uint8)(200-hc),hc,0,255);SDL_Rect hbar={20,SCREEN_HEIGHT-90,hpW,28};SDL_RenderFillRect(r,&hbar);
    SDL_SetRenderDrawColor(r,200,200,200,255);SDL_RenderDrawRect(r,&hb);
    char buf[64];sprintf(buf,"HP %d/%d",g->player.health,g->player.maxHealth);
    drawTextPro(r,fontSmall,buf,28,SCREEN_HEIGHT-88,255,255,255);
    if(texSprite_corazon)drawSprite(r,texSprite_corazon,340,SCREEN_HEIGHT-74,26);
    else drawHeart(r,340,SCREEN_HEIGHT-74,16,220,30,30);
    if(texSprite_moneda)drawSprite(r,texSprite_moneda,370,SCREEN_HEIGHT-74,28);
    else{SDL_SetRenderDrawColor(r,255,215,0,255);SDL_Rect gi={360,SCREEN_HEIGHT-88,16,16};SDL_RenderFillRect(r,&gi);}
    sprintf(buf,"ORO %d",g->player.gold);drawTextPro(r,fontSmall,buf,390,SCREEN_HEIGHT-88,255,215,0);
    if(texSprite_municion)drawSprite(r,texSprite_municion,560,SCREEN_HEIGHT-65,34);
    else drawAmmoIcon(r,560,SCREEN_HEIGHT-75,18);
    sprintf(buf,"%d",g->player.ammo);drawTextPro(r,fontSmall,buf,574,SCREEN_HEIGHT-88,80,200,255);
    char lb[16];sprintf(lb,"NVL %d",g->level);
    drawTextPro(r,fontSmall,lb,SCREEN_WIDTH/2-30,SCREEN_HEIGHT-88,g->level==1?255:220,g->level==1?215:100,g->level==1?0:30);
    if(g->player.shootCooldown>0){
        float pct=g->player.shootCooldown/weaponCooldown[g->player.currentWeapon];
        SDL_SetRenderDrawColor(r,40,40,40,220);SDL_Rect rb={SCREEN_WIDTH/2-60,SCREEN_HEIGHT-128,120,8};SDL_RenderFillRect(r,&rb);
        SDL_SetRenderDrawColor(r,255,140,0,255);SDL_Rect rl={SCREEN_WIDTH/2-60,SCREEN_HEIGHT-128,(int)(120*(1-pct)),8};SDL_RenderFillRect(r,&rl);}
    int alive=0;for(int i=0;i<g->enemyCount;i++)if(g->enemies[i].active)alive++;
    sprintf(buf,"ESPANOLES %d",alive);drawTextPro(r,fontSmall,buf,SCREEN_WIDTH-270,SCREEN_HEIGHT-88,255,60,60);
    sprintf(buf,"BAJAS %d",g->player.kills);drawTextPro(r,fontSmall,buf,SCREEN_WIDTH-270,SCREEN_HEIGHT-64,255,255,0);
    if(audioOK&&Mix_PausedMusic())drawTextPro(r,fontSmall,"[MUTE]",SCREEN_WIDTH-100,10,150,150,150);
    if(g->player.invulnerabilityTime>0&&(int)(g->player.invulnerabilityTime*10)%2){
        SDL_SetRenderDrawColor(r,255,0,0,65);SDL_Rect ov={0,0,SCREEN_WIDTH,SCREEN_HEIGHT};SDL_RenderFillRect(r,&ov);}

    /* FIX v15: Barra superior con records bien espaciados — sin amontonamiento
       Calculamos ancho disponible por slot y truncamos el nombre si es necesario */
    SDL_SetRenderDrawColor(r,0,0,0,200);SDL_Rect topBar={0,0,SCREEN_WIDTH,30};SDL_RenderFillRect(r,&topBar);
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);

    /* Timer centrado */
    char tBuf[32];formatTime(tBuf,g->playTimer);
    char timerStr[48];sprintf(timerStr,"TIEMPO  %s",tBuf);
    drawTextPro(r,fontSmall,timerStr,SCREEN_WIDTH/2-55,7,255,255,100);

    /* Records en la barra superior: cada uno en su tercio, bien separados */
    Uint8 medalR[3]={255,200,180},medalG[3]={215,200,120},medalB[3]={0,200,60};
    /* Ancho por record: evitamos el tercio central (donde está el timer) */
    /* Ponemos los 3 records a la izquierda del timer con separación fija */
    int recX[3]={8, SCREEN_WIDTH/2-320, SCREEN_WIDTH/2-170};
    /* O mejor: fila de records DEBAJO del timer, en la misma barra */
    /* Alternativa limpia: izquierda / centro-izq / centro-der */
    /* Calculamos posicion X para cada record de forma que no choquen */
    int slotW = (SCREEN_WIDTH/2 - 80) / 3;
    for(int ri=0;ri<MAX_RECORDS;ri++){
        char rName[12]; /* nombre truncado a 10 chars max */
        char rTime[16];
        char rBuf[40];
        if(g->records[ri].time<99990.0f){
            /* Truncar nombre a 9 caracteres para que quepa */
            snprintf(rName,10,"%s",g->records[ri].name);
            formatTime(rTime,g->records[ri].time);
            sprintf(rBuf,"#%d %-9s %s",ri+1,rName,rTime);
        } else {
            sprintf(rBuf,"#%d ---",ri+1);
        }
        int xPos = 8 + ri * slotW;
        drawTextPro(r,fontSmall,rBuf,xPos,7,medalR[ri],medalG[ri],medalB[ri]);
    }
}

/* ═══════════════════════════ MINIMAP ═══════════════════════════ */
static void renderMinimap(Game* g){
    SDL_Renderer* r=g->renderer;
    int ms=(g->level==1)?7:5,ox=SCREEN_WIDTH-g->mapW*ms-12,oy=35;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,0,0,0,200);SDL_Rect bg={ox-3,oy-3,g->mapW*ms+6,g->mapH*ms+6};SDL_RenderFillRect(r,&bg);
    for(int y=0;y<g->mapH;y++)for(int x=0;x<g->mapW;x++){
        switch(g->worldMap[y][x]){
            case TILE_EMPTY:        SDL_SetRenderDrawColor(r,55,55,55,255);break;
            case TILE_STONE_WALL:   SDL_SetRenderDrawColor(r,139,137,112,255);break;
            case TILE_PYRAMID_WALL: SDL_SetRenderDrawColor(r,190,140,70,255);break;
            case TILE_JADE_WALL:    SDL_SetRenderDrawColor(r,0,168,107,255);break;
            case TILE_GOLD_WALL:    SDL_SetRenderDrawColor(r,255,215,0,255);break;
            case TILE_DOOR:         SDL_SetRenderDrawColor(r,100,70,40,255);break;
            case TILE_DARK_WALL:    SDL_SetRenderDrawColor(r,30,25,40,255);break;
            case TILE_LAVA_WALL:    SDL_SetRenderDrawColor(r,200,60,10,255);break;
            default:                SDL_SetRenderDrawColor(r,55,55,55,255);break;}
        SDL_Rect tr={ox+x*ms,oy+y*ms,ms,ms};SDL_RenderFillRect(r,&tr);}
    for(int i=0;i<g->enemyCount;i++){
        if(!g->enemies[i].active)continue;
        int ex=ox+(int)(g->enemies[i].x/TILE_SIZE*ms),ey=oy+(int)(g->enemies[i].y/TILE_SIZE*ms);
        if(g->enemies[i].aiState==AI_PATROL)SDL_SetRenderDrawColor(r,200,80,80,255);
        else if(g->enemies[i].aiState==AI_FLANK)SDL_SetRenderDrawColor(r,255,140,0,255);
        else if(g->enemies[i].aiState==AI_PINCER)SDL_SetRenderDrawColor(r,255,0,200,255);
        else SDL_SetRenderDrawColor(r,255,0,0,255);
        SDL_Rect er={ex-2,ey-2,4,4};SDL_RenderFillRect(r,&er);}
    int px=ox+(int)(g->player.x/TILE_SIZE*ms),py=oy+(int)(g->player.y/TILE_SIZE*ms);
    SDL_SetRenderDrawColor(r,0,255,0,255);SDL_Rect pr={px-3,py-3,6,6};SDL_RenderFillRect(r,&pr);
    SDL_SetRenderDrawColor(r,255,255,0,255);
    SDL_RenderDrawLine(r,px,py,px+(int)(cosf(g->player.angle)*10),py+(int)(sinf(g->player.angle)*10));
}

/* ═══════════════════════════ MANOS AZTECA EN MENU ═══════════════════════════
   Dibuja las manos del jugador azteca sosteniendo el atlatl en la pantalla principal */
static void drawAztecHandsMenu(SDL_Renderer* r, float gameTime){
    int sw=SCREEN_WIDTH, sh=SCREEN_HEIGHT;
    /* Base: punto de anclaje en la parte baja central */
    int baseX = sw/2;
    int baseY = sh - 60;
    float bob = sinf(gameTime*1.8f)*8.0f;

    /* Color piel azteca */
    Uint8 skinR=195, skinG=150, skinB=105;
    Uint8 skinDR=160, skinDG=120, skinDB=80;

    /* ─── BRAZO IZQUIERDO ─── */
    /* Manga/brazalete de plumas */
    SDL_SetRenderDrawColor(r,180,40,0,255);
    SDL_Rect sleeveL={baseX-195,(int)(baseY-90+bob),55,80};SDL_RenderFillRect(r,&sleeveL);
    /* Detalle plumas manga */
    SDL_SetRenderDrawColor(r,220,180,0,255);
    for(int f=0;f<5;f++){SDL_Rect fl={baseX-193+f*10,(int)(baseY-92+bob),6,20};SDL_RenderFillRect(r,&fl);}
    /* Brazalete dorado izquierdo */
    SDL_SetRenderDrawColor(r,220,180,0,255);
    SDL_Rect braceletL={baseX-200,(int)(baseY-20+bob),65,16};SDL_RenderFillRect(r,&braceletL);
    SDL_SetRenderDrawColor(r,255,215,60,255);
    SDL_Rect braceletLsh={baseX-198,(int)(baseY-18+bob),30,6};SDL_RenderFillRect(r,&braceletLsh);
    /* Antebrazo izquierdo */
    SDL_SetRenderDrawColor(r,skinR,skinG,skinB,255);
    SDL_Rect forearmL={baseX-195,(int)(baseY-90+bob),55,72};SDL_RenderFillRect(r,&forearmL);
    /* Sombra/volumen antebrazo izq */
    SDL_SetRenderDrawColor(r,skinDR,skinDG,skinDB,255);
    SDL_Rect forearmLsh={baseX-143,(int)(baseY-90+bob),12,72};SDL_RenderFillRect(r,&forearmLsh);
    /* Mano izquierda (agarrando) */
    SDL_SetRenderDrawColor(r,skinR,skinG,skinB,255);
    SDL_Rect handL={baseX-205,(int)(baseY-8+bob),70,45};SDL_RenderFillRect(r,&handL);
    /* Dedos izquierda */
    SDL_SetRenderDrawColor(r,skinDR,skinDG,skinDB,255);
    for(int d=0;d<4;d++){SDL_Rect dg={baseX-200+d*14,(int)(baseY+30+bob),10,20};SDL_RenderFillRect(r,&dg);}
    /* Pulgar izquierda */
    SDL_SetRenderDrawColor(r,skinR,skinG,skinB,255);
    SDL_Rect thumbL={baseX-210,(int)(baseY-5+bob),16,28};SDL_RenderFillRect(r,&thumbL);
    /* Nudillos izquierdos */
    SDL_SetRenderDrawColor(r,(Uint8)(skinR+25),(Uint8)(skinG+20),(Uint8)(skinB+15),255);
    for(int k=0;k<4;k++){SDL_Rect kn={baseX-200+k*14,(int)(baseY-5+bob),9,10};SDL_RenderFillRect(r,&kn);}

    /* ─── BRAZO DERECHO ─── */
    SDL_SetRenderDrawColor(r,180,40,0,255);
    SDL_Rect sleeveR={baseX+140,(int)(baseY-90+bob),55,80};SDL_RenderFillRect(r,&sleeveR);
    SDL_SetRenderDrawColor(r,220,180,0,255);
    for(int f=0;f<5;f++){SDL_Rect fl={baseX+142+f*10,(int)(baseY-92+bob),6,20};SDL_RenderFillRect(r,&fl);}
    /* Brazalete dorado derecho */
    SDL_SetRenderDrawColor(r,220,180,0,255);
    SDL_Rect braceletR={baseX+135,(int)(baseY-20+bob),65,16};SDL_RenderFillRect(r,&braceletR);
    SDL_SetRenderDrawColor(r,255,215,60,255);
    SDL_Rect braceletRsh={baseX+137,(int)(baseY-18+bob),30,6};SDL_RenderFillRect(r,&braceletRsh);
    /* Antebrazo derecho */
    SDL_SetRenderDrawColor(r,skinR,skinG,skinB,255);
    SDL_Rect forearmR={baseX+140,(int)(baseY-90+bob),55,72};SDL_RenderFillRect(r,&forearmR);
    SDL_SetRenderDrawColor(r,skinDR,skinDG,skinDB,255);
    SDL_Rect forearmRsh={baseX+140,(int)(baseY-90+bob),12,72};SDL_RenderFillRect(r,&forearmRsh);
    /* Mano derecha */
    SDL_SetRenderDrawColor(r,skinR,skinG,skinB,255);
    SDL_Rect handR={baseX+135,(int)(baseY-8+bob),70,45};SDL_RenderFillRect(r,&handR);
    /* Dedos derecha */
    SDL_SetRenderDrawColor(r,skinDR,skinDG,skinDB,255);
    for(int d=0;d<4;d++){SDL_Rect dg={baseX+138+d*14,(int)(baseY+30+bob),10,20};SDL_RenderFillRect(r,&dg);}
    /* Pulgar derecha */
    SDL_SetRenderDrawColor(r,skinR,skinG,skinB,255);
    SDL_Rect thumbR={baseX+194,(int)(baseY-5+bob),16,28};SDL_RenderFillRect(r,&thumbR);
    /* Nudillos derechos */
    SDL_SetRenderDrawColor(r,(Uint8)(skinR+25),(Uint8)(skinG+20),(Uint8)(skinB+15),255);
    for(int k=0;k<4;k++){SDL_Rect kn={baseX+138+k*14,(int)(baseY-5+bob),9,10};SDL_RenderFillRect(r,&kn);}

    /* ─── ATLATL sostenido entre ambas manos ─── */
    /* Cuerpo del atlatl */
    SDL_SetRenderDrawColor(r,150,100,50,255);
    SDL_Rect shaft={baseX-160,(int)(baseY-130+bob),320,22};SDL_RenderFillRect(r,&shaft);
    /* Veta de madera */
    SDL_SetRenderDrawColor(r,130,85,35,255);
    SDL_Rect grain={baseX-158,(int)(baseY-126+bob),310,6};SDL_RenderFillRect(r,&grain);
    /* Punta de piedra del dardo */
    SDL_SetRenderDrawColor(r,200,200,220,255);
    int ptX=baseX+165; int ptY=(int)(baseY-148+bob);
    SDL_Rect arrowTip={ptX,(int)(baseY-148+bob),12,38};SDL_RenderFillRect(r,&arrowTip);
    SDL_SetRenderDrawColor(r,150,160,180,255);
    SDL_Rect arrowSh={ptX+2,(int)(baseY-146+bob),4,34};SDL_RenderFillRect(r,&arrowSh);
    /* Punta triangular */
    for(int row=0;row<12;row++){
        int w=12-row;
        SDL_Rect tip={ptX+(12-w)/2,(int)(baseY-160+bob)+row,w,1};SDL_RenderFillRect(r,&tip);
    }
    /* Plumas traseras del dardo */
    SDL_SetRenderDrawColor(r,220,40,40,255);
    SDL_Rect feathL={baseX-178,(int)(baseY-148+bob),10,30};SDL_RenderFillRect(r,&feathL);
    SDL_SetRenderDrawColor(r,255,215,0,255);
    SDL_Rect feathR={baseX-162,(int)(baseY-148+bob),10,30};SDL_RenderFillRect(r,&feathR);
    SDL_SetRenderDrawColor(r,220,40,40,255);
    SDL_Rect feathL2={baseX-178,(int)(baseY-115+bob),10,20};SDL_RenderFillRect(r,&feathL2);
    /* Decoraciones doradas del atlatl */
    SDL_SetRenderDrawColor(r,200,160,0,255);
    for(int d=0;d<6;d++){
        SDL_Rect dec={baseX-140+d*52,(int)(baseY-134+bob),8,30};SDL_RenderFillRect(r,&dec);
    }
    /* Brillo del atlatl */
    SDL_SetRenderDrawColor(r,190,140,70,255);
    SDL_Rect shaftSh={baseX-158,(int)(baseY-128+bob),310,6};SDL_RenderFillRect(r,&shaftSh);
}

/* ═══════════════════════════ PANTALLAS ═══════════════════════════ */
static void renderMenu(Game* g){
    SDL_Renderer* r=g->renderer;
    /* Fondo: portada.png si existe, si no degradado */
    if(texPortada){
        SDL_Rect dst={0,0,SCREEN_WIDTH,SCREEN_HEIGHT};
        SDL_RenderCopy(r,texPortada,NULL,&dst);
        /* Overlay semitransparente para que el texto sea legible */
        SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r,0,0,0,120);
        SDL_Rect ov={0,0,SCREEN_WIDTH,SCREEN_HEIGHT};SDL_RenderFillRect(r,&ov);
        SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
    } else {
        for(int y=0;y<SCREEN_HEIGHT;y++){Uint8 rv=(Uint8)(20+y*30/SCREEN_HEIGHT),gv=(Uint8)(10+y*20/SCREEN_HEIGHT);SDL_SetRenderDrawColor(r,rv,gv,0,255);SDL_Rect l={0,y,SCREEN_WIDTH,1};SDL_RenderFillRect(r,&l);}
    }

    float pulse=0.85f+0.15f*sinf(g->gameTime*2.5f);
    SDL_SetRenderDrawColor(r,(Uint8)(255*pulse),(Uint8)(200*pulse),0,255);SDL_Rect tb={SCREEN_WIDTH/2-300,60,600,100};SDL_RenderFillRect(r,&tb);
    drawTextPro(r,fontBig,"AZTEC WARRIOR",SCREEN_WIDTH/2-195,82,60,0,0);
    drawTextPro(r,fontSmall,"Defiende Tenochtitlan  -  3 Niveles",SCREEN_WIDTH/2-230,185,255,240,180);
    SDL_SetRenderDrawColor(r,180,140,0,255);SDL_Rect sep={SCREEN_WIDTH/2-250,215,500,2};SDL_RenderFillRect(r,&sep);
    drawTextPro(r,fontBig,"CONTROLES",SCREEN_WIDTH/2-110,230,0,210,130);
    drawTextPro(r,fontSmall,"W/S/A/D  - Mover",SCREEN_WIDTH/2-200,286,255,255,255);
    drawTextPro(r,fontSmall,"RATON    - Girar camara",SCREEN_WIDTH/2-200,310,255,255,255);
    drawTextPro(r,fontSmall,"CLIC IZQ - Disparar",SCREEN_WIDTH/2-200,334,255,100,100);
    drawTextPro(r,fontSmall,"ESPACIO  - Brincar",SCREEN_WIDTH/2-200,358,100,200,255);
    drawTextPro(r,fontSmall,"Q        - Cambiar arma",SCREEN_WIDTH/2-200,382,255,215,0);
    drawTextPro(r,fontSmall,"M        - Silenciar musica",SCREEN_WIDTH/2-200,406,100,200,100);
    drawTextPro(r,fontSmall,"P / ESC  - Pausa / Salir",SCREEN_WIDTH/2-200,430,180,180,180);
    SDL_SetRenderDrawColor(r,180,140,0,255);SDL_Rect sep2={SCREEN_WIDTH/2-250,455,500,2};SDL_RenderFillRect(r,&sep2);
    drawTextPro(r,fontSmall,"MEJORES TIEMPOS:",SCREEN_WIDTH/2-120,462,255,215,0);
    Uint8 mR[3]={255,200,180},mG[3]={215,200,120},mB[3]={0,200,60};
    for(int ri=0;ri<MAX_RECORDS;ri++){
        char rBuf[64];
        char rName[12];
        if(g->records[ri].time<99990.0f){
            snprintf(rName,10,"%s",g->records[ri].name);
            char rt[16];formatTime(rt,g->records[ri].time);
            sprintf(rBuf,"#%d  %-10s  %s",ri+1,rName,rt);
        } else sprintf(rBuf,"#%d  ---",ri+1);
        drawTextPro(r,fontSmall,rBuf,SCREEN_WIDTH/2-200,480+ri*22,mR[ri],mG[ri],mB[ri]);}
    int blink=(SDL_GetTicks()/500)%2;
    if(blink){SDL_SetRenderDrawColor(r,255,215,0,255);SDL_Rect sb={SCREEN_WIDTH/2-180,560,360,60};SDL_RenderFillRect(r,&sb);drawTextPro(r,fontBig,"PRESIONA  B",SCREEN_WIDTH/2-165,576,0,0,0);}
    else{SDL_SetRenderDrawColor(r,180,140,0,255);SDL_Rect sb={SCREEN_WIDTH/2-180,560,360,60};SDL_RenderFillRect(r,&sb);drawTextPro(r,fontBig,"PRESIONA  B",SCREEN_WIDTH/2-165,576,255,215,0);}
    drawTextPro(r,fontSmall,"v15 - PNG externos | 3 Niveles | Jefe Final",10,SCREEN_HEIGHT-30,100,100,80);
}

static void renderLevelTransition(Game* g){
    SDL_Renderer* r=g->renderer;SDL_SetRenderDrawColor(r,0,0,0,255);SDL_RenderClear(r);
    int nextLevel=g->level+1;
    Uint8 bR=(nextLevel==3)?120:80,bG=(nextLevel==3)?0:20,bB2=0;
    SDL_SetRenderDrawColor(r,bR,bG,bB2,255);
    SDL_Rect top={0,0,SCREEN_WIDTH,SCREEN_HEIGHT/3};SDL_RenderFillRect(r,&top);
    SDL_SetRenderDrawColor(r,0,0,0,255);SDL_Rect mid={0,SCREEN_HEIGHT/3,SCREEN_WIDTH,SCREEN_HEIGHT/3};SDL_RenderFillRect(r,&mid);
    SDL_Rect bot={0,SCREEN_HEIGHT*2/3,SCREEN_WIDTH,SCREEN_HEIGHT/3};
    SDL_SetRenderDrawColor(r,bR,bG,bB2,255);SDL_RenderFillRect(r,&bot);
    char completado[64];sprintf(completado,"NIVEL %d COMPLETADO!",g->level);
    drawTextPro(r,fontBig,completado,SCREEN_WIDTH/2-230,155,255,215,0);
    if(nextLevel==2){
        drawTextPro(r,fontSmall,"Preparate para el nivel 2...",SCREEN_WIDTH/2-200,240,220,220,220);
        drawTextPro(r,fontBig,"NIVEL  2",SCREEN_WIDTH/2-110,285,220,50,0);
        drawTextPro(r,fontSmall,"70 HP  |  30 guerreros  |  IA cooperativa",SCREEN_WIDTH/2-290,380,200,80,30);
    } else {
        drawTextPro(r,fontSmall,"El enemigo llama a su capitan...",SCREEN_WIDTH/2-240,240,220,150,150);
        drawTextPro(r,fontBig,"NIVEL  3  - BATALLA FINAL",SCREEN_WIDTH/2-290,285,255,50,0);
        drawTextPro(r,fontSmall,"90 HP  |  55 soldados  |  Jefe: Hernan Cortes",SCREEN_WIDTH/2-320,355,255,80,0);
        drawTextPro(r,fontSmall,"Mapa 48x48  |  Rampas  |  Reduccion de dano",SCREEN_WIDTH/2-320,380,200,80,30);
    }
    float pct=1.0f-(g->transitionTimer/3.0f);
    SDL_SetRenderDrawColor(r,60,20,0,255);SDL_Rect lbg={SCREEN_WIDTH/2-200,490,400,20};SDL_RenderFillRect(r,&lbg);
    SDL_SetRenderDrawColor(r,255,100,0,255);SDL_Rect lb2={SCREEN_WIDTH/2-200,490,(int)(400*pct),20};SDL_RenderFillRect(r,&lb2);
    SDL_SetRenderDrawColor(r,255,215,0,255);SDL_RenderDrawRect(r,&lbg);
    if((SDL_GetTicks()/400)%2)drawTextPro(r,fontSmall,"Entrando...",SCREEN_WIDTH/2-65,522,255,200,80);
}
static void renderGameOver(Game* g){
    SDL_Renderer* r=g->renderer;
    for(int y=0;y<SCREEN_HEIGHT;y++){Uint8 rv=(Uint8)(80-y*40/SCREEN_HEIGHT);SDL_SetRenderDrawColor(r,rv,0,0,255);SDL_Rect l={0,y,SCREEN_WIDTH,1};SDL_RenderFillRect(r,&l);}
    drawTextPro(r,fontBig,"DERROTA",SCREEN_WIDTH/2-105,150,255,50,50);
    char buf[64];
    sprintf(buf,"Nivel: %d",g->level);drawTextPro(r,fontSmall,buf,SCREEN_WIDTH/2-100,280,200,200,200);
    sprintf(buf,"Bajas: %d",g->player.kills);drawTextPro(r,fontSmall,buf,SCREEN_WIDTH/2-90,310,255,255,255);
    sprintf(buf,"Oro:   %d",g->player.gold);drawTextPro(r,fontSmall,buf,SCREEN_WIDTH/2-90,340,255,215,0);
    char tb[32];formatTime(tb,g->playTimer);
    char tl[48];sprintf(tl,"Tiempo: %s",tb);drawTextPro(r,fontSmall,tl,SCREEN_WIDTH/2-90,370,255,255,100);
    if((SDL_GetTicks()/500)%2)drawTextPro(r,fontBig,"R - Reintentar",SCREEN_WIDTH/2-170,450,255,255,0);
}
static void renderVictory(Game* g){
    SDL_Renderer* r=g->renderer;
    for(int y=0;y<SCREEN_HEIGHT;y++){Uint8 gv=(Uint8)(60+y*30/SCREEN_HEIGHT);SDL_SetRenderDrawColor(r,0,gv,20,255);SDL_Rect l={0,y,SCREEN_WIDTH,1};SDL_RenderFillRect(r,&l);}
    float pulse=0.8f+0.2f*sinf(g->gameTime*3.0f);
    drawTextPro(r,fontBig,"VICTORIA!",SCREEN_WIDTH/2-130,80,(Uint8)(255*pulse),(Uint8)(215*pulse),0);
    drawTextPro(r,fontSmall,"Tenochtitlan esta a salvo!",SCREEN_WIDTH/2-200,155,220,220,180);
    char tbuf[32];formatTime(tbuf,g->playTimer);
    char tline[64];sprintf(tline,"Tu tiempo: %s",tbuf);
    drawTextPro(r,fontBig,tline,SCREEN_WIDTH/2-210,195,255,255,80);
    char buf2[64];
    sprintf(buf2,"Bajas: %d",g->player.kills);drawTextPro(r,fontSmall,buf2,SCREEN_WIDTH/2-80,255,255,255,255);
    sprintf(buf2,"Oro:   %d",g->player.gold);drawTextPro(r,fontSmall,buf2,SCREEN_WIDTH/2-80,280,255,215,0);
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r,0,80,30,220);SDL_Rect rt={SCREEN_WIDTH/2-280,315,560,175};SDL_RenderFillRect(r,&rt);
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(r,255,215,0,255);SDL_RenderDrawRect(r,&rt);
    drawTextPro(r,fontSmall,"=== MEJORES TIEMPOS ===",SCREEN_WIDTH/2-160,322,255,215,0);
    Uint8 rR[3]={255,200,180},rG[3]={215,200,120},rB[3]={0,200,60};
    for(int ri=0;ri<MAX_RECORDS;ri++){
        char rt2[80],rtm[16],rName[12];
        if(g->records[ri].time<99990.0f){
            snprintf(rName,10,"%s",g->records[ri].name);
            formatTime(rtm,g->records[ri].time);
            sprintf(rt2,"#%d  %-12s  %s",ri+1,rName,rtm);
        } else sprintf(rt2,"#%d  ---",ri+1);
        drawTextPro(r,fontSmall,rt2,SCREEN_WIDTH/2-230,348+ri*44,rR[ri],rG[ri],rB[ri]);}
    if((SDL_GetTicks()/500)%2)drawTextPro(r,fontBig,"R - Jugar de nuevo",SCREEN_WIDTH/2-215,510,255,255,0);
}
static void renderEnterName(Game* g){
    SDL_Renderer* r=g->renderer;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    for(int y=0;y<SCREEN_HEIGHT;y++){Uint8 gv=(Uint8)(40+y*20/SCREEN_HEIGHT);SDL_SetRenderDrawColor(r,0,gv,15,255);SDL_Rect l={0,y,SCREEN_WIDTH,1};SDL_RenderFillRect(r,&l);}
    SDL_SetRenderDrawColor(r,0,60,20,255);
    SDL_Rect box={SCREEN_WIDTH/2-280,SCREEN_HEIGHT/2-140,560,290};SDL_RenderFillRect(r,&box);
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(r,255,215,0,255);SDL_RenderDrawRect(r,&box);
    drawTextPro(r,fontBig,"NUEVO RECORD!",SCREEN_WIDTH/2-185,SCREEN_HEIGHT/2-125,255,215,0);
    char tbuf[32];formatTime(tbuf,g->playTimer);
    char tline[48];sprintf(tline,"Tu tiempo: %s",tbuf);
    drawTextPro(r,fontSmall,tline,SCREEN_WIDTH/2-120,SCREEN_HEIGHT/2-65,255,255,100);
    char slotMsg[48];sprintf(slotMsg,"Lugar #%d en el ranking!",g->newRecordSlot+1);
    drawTextPro(r,fontSmall,slotMsg,SCREEN_WIDTH/2-140,SCREEN_HEIGHT/2-40,200,255,200);
    drawTextPro(r,fontSmall,"Ingresa tu nombre (ENTER confirma):",SCREEN_WIDTH/2-230,SCREEN_HEIGHT/2,220,220,180);
    SDL_SetRenderDrawColor(r,0,0,0,255);
    SDL_Rect inputBox={SCREEN_WIDTH/2-200,SCREEN_HEIGHT/2+30,400,38};SDL_RenderFillRect(r,&inputBox);
    SDL_SetRenderDrawColor(r,255,215,0,255);SDL_RenderDrawRect(r,&inputBox);
    char display[MAX_NAME+4];snprintf(display,sizeof(display),"%s",g->nameInput);
    if((SDL_GetTicks()/500)%2){display[g->nameLen]='_';display[g->nameLen+1]='\0';}
    drawTextPro(r,fontBig,display,SCREEN_WIDTH/2-190,SCREEN_HEIGHT/2+36,255,255,255);
    drawTextPro(r,fontSmall,"(ESC = cancelar)",SCREEN_WIDTH/2-100,SCREEN_HEIGHT/2+82,120,120,120);
}

static void render(Game* g){
    SDL_SetRenderDrawColor(g->renderer,0,0,0,255);SDL_RenderClear(g->renderer);
    switch(g->state){
        case STATE_MENU:renderMenu(g);break;
        case STATE_LEVEL_TRANSITION:renderLevelTransition(g);break;
        case STATE_GAME_OVER:renderGameOver(g);break;
        case STATE_VICTORY:renderVictory(g);break;
        case STATE_ENTER_NAME:renderEnterName(g);break;
        case STATE_PAUSED:case STATE_PLAYING:
            render3DView(g);renderWeapon(g);renderHUD(g);renderMinimap(g);
            if(g->state==STATE_PAUSED){
                SDL_SetRenderDrawBlendMode(g->renderer,SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(g->renderer,0,0,0,170);SDL_Rect ov={0,0,SCREEN_WIDTH,SCREEN_HEIGHT};SDL_RenderFillRect(g->renderer,&ov);
                drawTextPro(g->renderer,fontBig,"PAUSA",SCREEN_WIDTH/2-85,SCREEN_HEIGHT/2-50,255,255,255);
                drawTextPro(g->renderer,fontSmall,"P para continuar",SCREEN_WIDTH/2-125,SCREEN_HEIGHT/2+20,255,255,0);}
            break;}
    SDL_RenderPresent(g->renderer);
}

/* ═══════════════════════════ SPAWN / LOAD ═══════════════════════════ */
static void spawnEnemiesForLevel(Game* g){
    int count=(g->level==1)?20:(g->level==2)?30:55;
    int hp=(g->level==1)?50:(g->level==2)?70:90;
    float spd=(g->level==1)?1.3f:(g->level==2)?1.6f:1.9f;
    float alert=(g->level==1)?520:(g->level==2)?700:800;
    g->enemyCount=count;
    for(int i=0;i<count;i++){
        Enemy* e=&g->enemies[i];
        memset(e,0,sizeof(Enemy));
        e->active=1;e->health=e->maxHealth=hp;e->speed=spd;e->alertDistance=alert;
        e->aiState=AI_PATROL;e->aiTimer=2.0f+(float)rand()/RAND_MAX*2.0f;
        e->strafeDir=(rand()%2)?1.0f:-1.0f;
        e->alertedBy=-1;e->squadRole=i%4;
        e->flankAngle=(float)(i%4)*(float)M_PI/2.0f;
        e->coordTimer=0;
        do{e->x=TILE_SIZE*(3+rand()%(g->mapW-6));e->y=TILE_SIZE*(3+rand()%(g->mapH-6));}
        while(checkCollisionR(g,e->x,e->y,ENEMY_RADIUS)||
              vec_dist(e->x,e->y,g->player.x,g->player.y)<400);
        e->angle=((float)rand()/RAND_MAX)*2*(float)M_PI;
        e->lastValidX=e->x;e->lastValidY=e->y;
        e->walkCycle=((float)rand()/RAND_MAX)*6.28f;
    }
}
static void loadLevel(Game* g,int level){
    g->level=level;
    for(int i=0;i<MAX_COINS;i++)g->coins[i].active=0;
    for(int i=0;i<MAX_HEARTS;i++)g->hearts[i].active=0;
    for(int i=0;i<MAX_AMMO_DROPS;i++)g->ammoDrops[i].active=0;
    for(int i=0;i<MAX_BULLETS;i++)g->bullets[i].active=0;
    for(int i=0;i<MAX_PARTICLES;i++)g->particles[i].active=0;
    for(int i=0;i<MAX_ENEMIES;i++)g->enemies[i].active=0;
    if(level==1)generateMap1(g);else if(level==2)generateMap2(g);else generateMap3(g);
    g->player.x=TILE_SIZE*3.5f;g->player.y=TILE_SIZE*3.5f;
    g->player.angle=0;g->player.z=0;g->player.velZ=0;g->player.onGround=1;
    spawnEnemiesForLevel(g);
    int cC=(level==1)?15:(level==2)?25:40;
    for(int i=0;i<cC;i++){float x=TILE_SIZE*(3+rand()%(g->mapW-6)),y=TILE_SIZE*(3+rand()%(g->mapH-6));if(!checkCollision(g,x,y))spawnCoin(g,x,y,10+rand()%30);}
    int hC=(level==1)?6:(level==2)?10:15,hp2=0;
    while(hp2<hC){float x=TILE_SIZE*(2+rand()%(g->mapW-4)),y=TILE_SIZE*(2+rand()%(g->mapH-4));if(!checkCollision(g,x,y)&&vec_dist(x,y,g->player.x,g->player.y)>200){spawnHeart(g,x,y,25);hp2++;}}
    int aC=(level==1)?5:(level==2)?10:18,ap=0;
    while(ap<aC){float x=TILE_SIZE*(2+rand()%(g->mapW-4)),y=TILE_SIZE*(2+rand()%(g->mapH-4));if(!checkCollision(g,x,y)&&vec_dist(x,y,g->player.x,g->player.y)>150){spawnAmmoDrop(g,x,y,15+rand()%20);ap++;}}
    if(level==3){
        g->bossActive=1;g->bossPhase=1;
        g->bossX=TILE_SIZE*23.5f;g->bossY=TILE_SIZE*23.5f;
        g->bossHP=g->bossMaxHP=600;
        g->bossShootTimer=2.0f;g->bossMoveTimer=0;
    }
    playMusicForLevel(level);
    printf("[OK] Nivel %d: %dx%d, %d enemigos (%d HP)\n",level,g->mapW,g->mapH,g->enemyCount,(level==1)?50:(level==2)?70:90);
}

/* FIX v15: resetear solo el 2do y 3er record al iniciar, manteniendo el 1ro */
static void resetRecordsSlots2and3(Game* g){
    snprintf(g->records[1].name,MAX_NAME+1,"---"); g->records[1].time=99999.0f;
    snprintf(g->records[2].name,MAX_NAME+1,"---"); g->records[2].time=99999.0f;
    saveRecords(g);
}

static void initGame(Game* g){
    SDL_Window* win=g->window;SDL_Renderer* ren=g->renderer;
    Record savedRecs[MAX_RECORDS];
    memcpy(savedRecs,g->records,sizeof(savedRecs));
    int hadRecords=g->records[0].time<99990.0f;
    memset(g,0,sizeof(Game));g->window=win;g->renderer=ren;g->running=1;
    if(hadRecords)memcpy(g->records,savedRecs,sizeof(savedRecs));
    else loadRecords(g);
    g->player.health=g->player.maxHealth=100;g->player.ammo=50;
    g->player.speed=3.8f;g->player.currentWeapon=WEAPON_ATLATL;
    g->playTimer=0.0f;g->timerRunning=0;g->newRecordSlot=-1;
    g->nameInput[0]='\0';g->nameLen=0;
    loadLevel(g,1);g->state=STATE_MENU;g->lastTime=SDL_GetTicks();
}

/* ═══════════════════════════ EVENTOS ═══════════════════════════ */
static void handleEvents(Game* g){
    SDL_Event ev;
    while(SDL_PollEvent(&ev)){
        if(ev.type==SDL_QUIT){g->running=0;return;}
        if(g->state==STATE_ENTER_NAME){
            if(ev.type==SDL_KEYDOWN){
                SDL_Keycode k=ev.key.keysym.sym;
                if(k==SDLK_RETURN||k==SDLK_KP_ENTER){
                    if(g->nameLen==0){snprintf(g->nameInput,MAX_NAME+1,"Azteca");g->nameLen=6;}
                    insertRecord(g,g->newRecordSlot,g->nameInput,g->playTimer);
                    g->newRecordSlot=-1;g->state=STATE_VICTORY;
                } else if(k==SDLK_ESCAPE){g->newRecordSlot=-1;g->state=STATE_VICTORY;}
                else if(k==SDLK_BACKSPACE&&g->nameLen>0){g->nameLen--;g->nameInput[g->nameLen]='\0';}}
            if(ev.type==SDL_TEXTINPUT){
                int addLen=(int)strlen(ev.text.text);
                if(g->nameLen+addLen<=MAX_NAME){
                    strncat(g->nameInput,ev.text.text,MAX_NAME-g->nameLen);
                    g->nameLen=(int)strlen(g->nameInput);}}
            continue;}
        if(ev.type==SDL_MOUSEMOTION&&g->mouseCaptured&&g->state==STATE_PLAYING)
            g->player.angle+=ev.motion.xrel*0.002f;
        if(ev.type==SDL_MOUSEBUTTONDOWN&&ev.button.button==SDL_BUTTON_LEFT){
            if(!g->mouseCaptured&&g->state==STATE_PLAYING)captureMouse(g,1);
            else g->mouseShoot=1;}
        if(ev.type==SDL_MOUSEBUTTONUP&&ev.button.button==SDL_BUTTON_LEFT)g->mouseShoot=0;
        if(ev.type==SDL_KEYDOWN){
            SDL_Keycode k=ev.key.keysym.sym;
            if(k==SDLK_ESCAPE){
                if(g->mouseCaptured&&g->state==STATE_PLAYING){captureMouse(g,0);g->state=STATE_PAUSED;}
                else g->running=0;return;}
            if(g->state==STATE_MENU&&(k==SDLK_b||k==SDLK_SPACE||k==SDLK_RETURN)){
                g->state=STATE_PLAYING;captureMouse(g,1);
                g->timerRunning=1;g->playTimer=0.0f;SDL_StartTextInput();}
            if(g->state==STATE_PLAYING&&k==SDLK_p){g->state=STATE_PAUSED;captureMouse(g,0);if(audioOK)Mix_PauseMusic();g->timerRunning=0;}
            if(g->state==STATE_PAUSED&&k==SDLK_p){g->state=STATE_PLAYING;captureMouse(g,1);if(audioOK)Mix_ResumeMusic();g->timerRunning=1;}
            if((g->state==STATE_GAME_OVER||g->state==STATE_VICTORY)&&k==SDLK_r){captureMouse(g,0);initGame(g);}
            if(g->state==STATE_PLAYING&&k==SDLK_q)
                g->player.currentWeapon=(WeaponType)((g->player.currentWeapon+1)%WEAPON_COUNT);
            if(g->state==STATE_PLAYING&&k==SDLK_SPACE&&g->player.onGround){g->player.velZ=JUMP_VELOCITY;g->player.onGround=0;}
            if(k==SDLK_m&&audioOK){if(Mix_PausedMusic())Mix_ResumeMusic();else Mix_PauseMusic();}}}
}

/* ═══════════════════════════ UPDATE ═══════════════════════════ */
static void update(Game* g){
    Uint32 now=SDL_GetTicks();g->deltaTime=(now-g->lastTime)/1000.0f;g->lastTime=now;
    if(g->deltaTime>0.05f)g->deltaTime=0.05f;g->gameTime+=g->deltaTime;
    if(g->timerRunning&&g->state==STATE_PLAYING)g->playTimer+=g->deltaTime;
    if(g->state==STATE_LEVEL_TRANSITION){
        g->transitionTimer-=g->deltaTime;
        if(g->transitionTimer<=0){loadLevel(g,g->level+1);g->state=STATE_PLAYING;captureMouse(g,1);g->timerRunning=1;}
        return;}
    if(g->state!=STATE_PLAYING)return;
    const Uint8* keys=SDL_GetKeyboardState(NULL);
    float spd=g->player.speed,newX=g->player.x,newY=g->player.y;
    if(keys[SDL_SCANCODE_W]){newX+=cosf(g->player.angle)*spd;newY+=sinf(g->player.angle)*spd;}
    if(keys[SDL_SCANCODE_S]){newX-=cosf(g->player.angle)*spd;newY-=sinf(g->player.angle)*spd;}
    if(keys[SDL_SCANCODE_A]){newX+=cosf(g->player.angle-(float)M_PI/2)*spd;newY+=sinf(g->player.angle-(float)M_PI/2)*spd;}
    if(keys[SDL_SCANCODE_D]){newX+=cosf(g->player.angle+(float)M_PI/2)*spd;newY+=sinf(g->player.angle+(float)M_PI/2)*spd;}
    if(keys[SDL_SCANCODE_LEFT])g->player.angle-=0.045f;
    if(keys[SDL_SCANCODE_RIGHT])g->player.angle+=0.045f;

    /* FIX v16: Colision del jugador — margen pequeño, ejes totalmente independientes,
       sin chequeo diagonal para evitar atascarse en esquinas */
    float m=PLAYER_MARGIN;
    /* Eje X completamente independiente */
    if(!checkCollision(g,newX+m,g->player.y) && !checkCollision(g,newX-m,g->player.y))
        g->player.x = newX;
    /* Eje Y completamente independiente */
    if(!checkCollision(g,g->player.x,newY+m) && !checkCollision(g,g->player.x,newY-m))
        g->player.y = newY;

    /* Rampas */
    if(g->level==3){
        int smx=(int)(g->player.x/TILE_SIZE),smy=(int)(g->player.y/TILE_SIZE);
        if(smx>=0&&smx<g->mapW&&smy>=0&&smy<g->mapH){
            float targetZ=g->slopeMap[smy][smx]*1.2f;
            if(targetZ>0.0f){
                g->player.z+=(targetZ-g->player.z)*0.15f;
                g->player.onGround=1;g->player.velZ=0;
            }
        }
    }
    if(!g->player.onGround){
        g->player.velZ-=GRAVITY*g->deltaTime;g->player.z+=g->player.velZ*g->deltaTime;
        if(g->player.z<=0){g->player.z=0;g->player.velZ=0;g->player.onGround=1;}}
    int moving=keys[SDL_SCANCODE_W]||keys[SDL_SCANCODE_S]||keys[SDL_SCANCODE_A]||keys[SDL_SCANCODE_D];
    if(moving&&g->player.onGround)g->player.weaponBob+=g->deltaTime*8;else g->player.weaponBob*=0.85f;
    if(g->player.weaponSwing>0)g->player.weaponSwing-=g->deltaTime*6;
    if(g->player.weaponSwing<0)g->player.weaponSwing=0;
    if(g->player.shootCooldown>0)g->player.shootCooldown-=g->deltaTime;
    int wantShoot=g->mouseShoot||keys[SDL_SCANCODE_F]||keys[SDL_SCANCODE_LCTRL];
    if(wantShoot&&g->player.shootCooldown<=0&&g->player.ammo>0){
        WeaponType wt=g->player.currentWeapon;
        shootBullet(g,g->player.x,g->player.y,g->player.angle,1,weaponBulletSpd[wt],weaponDamage[wt]);
        g->player.shootCooldown=weaponCooldown[wt];g->player.ammo--;g->player.weaponSwing=1.0f;
        spawnParticles(g,g->player.x+cosf(g->player.angle)*30,g->player.y+sinf(g->player.angle)*30,3,255,200,80);
        playSoundShoot();}
    if(g->player.invulnerabilityTime>0)g->player.invulnerabilityTime-=g->deltaTime;
    static float ammoTimer=0;ammoTimer+=g->deltaTime;
    if(ammoTimer>3.0f&&g->player.ammo<999){g->player.ammo++;ammoTimer=0;}

    /* JEFE FINAL */
    if(g->level==3&&g->bossActive){
        float bdx=g->player.x-g->bossX,bdy=g->player.y-g->bossY;
        float bdist=sqrtf(bdx*bdx+bdy*bdy);
        g->bossAngle=atan2f(bdy,bdx);
        float bspd=(g->bossPhase==2)?2.8f:1.8f;
        float nbx=g->bossX+cosf(g->bossAngle)*bspd;
        float nby=g->bossY+sinf(g->bossAngle)*bspd;
        if(!checkCollisionR(g,nbx,nby,32.0f)){g->bossX=nbx;g->bossY=nby;}
        g->bossShootTimer-=g->deltaTime;
        if(g->bossShootTimer<=0){
            int shots=(g->bossPhase==2)?5:3;
            for(int i=0;i<shots;i++){
                float spread=((float)i/shots-0.5f)*0.4f;
                shootBullet(g,g->bossX,g->bossY,g->bossAngle+spread,0,10,20+g->bossPhase*5);
            }
            g->bossShootTimer=(g->bossPhase==2)?0.8f:1.4f;
        }
        if(g->bossHP<g->bossMaxHP*0.5f&&g->bossPhase==1){
            g->bossPhase=2;spawnParticles(g,g->bossX,g->bossY,30,255,50,0);
        }
        for(int i=0;i<MAX_BULLETS;i++){
            Bullet* b=&g->bullets[i];if(!b->active||!b->fromPlayer)continue;
            if(vec_dist(b->x,b->y,g->bossX,g->bossY)<48){
                g->bossHP-=b->damage;b->active=0;
                spawnParticles(g,g->bossX,g->bossY,12,255,100,0);playSoundHit();
                if(g->bossHP<=0){
                    g->bossActive=0;
                    spawnParticles(g,g->bossX,g->bossY,50,255,200,0);
                    for(int c=0;c<8;c++)spawnCoin(g,g->bossX+(rand()%100-50),g->bossY+(rand()%100-50),200);
                    for(int h=0;h<3;h++)spawnHeart(g,g->bossX+(rand()%60-30),g->bossY+(rand()%60-30),50);
                }
            }
        }
        /* FIX v15: Daño por contacto del jefe reducido en nivel 3 */
        if(bdist<50&&g->player.invulnerabilityTime<=0){
            int bossDmg=(g->bossPhase==2)?9:6; /* antes 15 */
            g->player.health-=bossDmg;g->player.invulnerabilityTime=1.0f;
            spawnParticles(g,g->player.x,g->player.y,8,COLOR_BLOOD);playSoundHit();
            if(g->player.health<=0)g->state=STATE_GAME_OVER;
        }
    }
    updateBullets(g);updateEnemies(g);updateCoins(g);updateHearts(g);updateAmmoDrops(g);updateParticles(g);
    int alive=0;for(int i=0;i<g->enemyCount;i++)if(g->enemies[i].active)alive++;
    int bossAlive=(g->level==3&&g->bossActive)?1:0;
    if(alive==0&&!bossAlive){
        g->timerRunning=0;
        if(g->level==1){
            g->state=STATE_LEVEL_TRANSITION;g->transitionTimer=3.0f;captureMouse(g,0);
        } else if(g->level==2){
            g->state=STATE_LEVEL_TRANSITION;g->transitionTimer=3.0f;captureMouse(g,0);
        } else {
            if(audioOK)Mix_HaltMusic();
            captureMouse(g,0);
            int slot=checkRecord(g,g->playTimer);
            if(slot>=0){g->newRecordSlot=slot;g->nameInput[0]='\0';g->nameLen=0;SDL_StartTextInput();g->state=STATE_ENTER_NAME;}
            else g->state=STATE_VICTORY;}}
}

/* ═══════════════════════════ MAIN ═══════════════════════════ */
int main(int argc,char* argv[]){
    (void)argc;(void)argv;
    printf("============================================\n");
    printf("  AZTEC WARRIOR v16 - Portada + Suelo tileado\n");
    printf("============================================\n");
    printf("  + portada.png como fondo del menu\n");
    printf("  + suelo.png tileado en los 3 niveles\n");
    printf("  + Manos azteca en HUD durante el juego\n");
    printf("  + Fix esquinas: colision ejes independientes\n");
    printf("============================================\n\n");
    SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
    initAudio(); initFonts(); initTextures();
    Game game; memset(&game,0,sizeof(Game));
    loadRecords(&game);

    /* FIX v15: Resetear 2do y 3er record, conservar el 1ro */
    resetRecordsSlots2and3(&game);

    game.window=SDL_CreateWindow(
        "AZTEC WARRIOR v15",
        SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
        0,0,SDL_WINDOW_FULLSCREEN_DESKTOP|SDL_WINDOW_SHOWN);
    game.renderer=SDL_CreateRenderer(game.window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
    SDL_GetRendererOutputSize(game.renderer,&SCREEN_WIDTH,&SCREEN_HEIGHT);
    printf("[OK] Resolucion: %dx%d (fullscreen)\n",SCREEN_WIDTH,SCREEN_HEIGHT);
    zBuffer=(float*)malloc(SCREEN_WIDTH*sizeof(float));
    createScreenTexture(game.renderer);
    initSprites(game.renderer);
    srand((unsigned)time(NULL));
    initGame(&game);
    while(game.running){handleEvents(&game);update(&game);render(&game);SDL_Delay(1);}
    captureMouse(&game,0);
    SDL_StopTextInput();
    printf("\nFin - Bajas=%d Oro=%d Tiempo=%.1fs\n",game.player.kills,game.player.gold,game.playTimer);
    SDL_DestroyRenderer(game.renderer);SDL_DestroyWindow(game.window);
    if(zBuffer){free(zBuffer);zBuffer=NULL;}
    if(frameBuf){free(frameBuf);frameBuf=NULL;}
    if(screenTex){SDL_DestroyTexture(screenTex);screenTex=NULL;}
    freeSprites();
    closeAudio(); closeFonts(); SDL_Quit();
    return 0;
}