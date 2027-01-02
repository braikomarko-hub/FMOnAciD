/* SkiZzo F0b, test 5: t5 <K 5|0> <x|y> <seed> <flags> <file>: a random session in which the old voice K (x), or the new
 * voice of its kind in its place with the same parameters and hits (y), plays among the others: its samples (and for the
 * hi-hat the mix: voice 7 is mixed after the others, where the FX bus's saturating sums may differ) must be the same.
 * flags: 1 the other voices' LFOs and velocities move things, 2 their random filter and FILTER cross modulation,
 * 4 voice K's LFOs and velocity aimed at other voices and the effects, 8 it turns 303 and back.
 * Random LFO waves (one shared generator) are left out, and K's nodes aimed at a knob that holds a voice's name. Written by Claude (Anthropic), the independent review of F0b. */
#include <stdlib.h>
#include "../../tests/skizzo_f0b/host.h"
static uint32_t R=1; static uint32_t rn(uint32_t n){R^=R<<13;R^=R>>17;R^=R<<5;return (R>>5)%n;}
static uint32_t rval(uint32_t p){uint32_t m=p<NUM_PARAMS?par_max(p):par_max_k(p);return rn(m+1);}
/* K y seed flags: 1 partners' LFO/velo nodes on, 2 partners' random filter & xmod filter on, 4 own nodes past itself, 8 303 */
int main(int c,char**a){
 int16_t ml[BLOCK],mr[BLOCK]; uint32_t K=atoi(a[1]),y=a[2][0]=='y',b,F=atoi(a[4]),NV=K==5?6:7,me=y?NV:K; R=atoi(a[3])*2654435761u|1;
 FILE*f=fopen(a[5],"wb"); eng_init();
 {uint32_t t;for(t=0;t<8;t++)sk_trk_v[t]=t<6?t:5;memset(sk_trk_open,0,8);sk_trk_v[K]=me;sk_trk_v[6]=K==5?me:5;sk_trk_open[6]=1;}
 if(y){vc[NV].osc.rng=0x9E3779B9u+0x01000193u*(3u*K);vc[NV].mod.rng=0x9E3779B9u+0x01000193u*(3u*K+1);vc[NV].mod2.rng=0x9E3779B9u+0x01000193u*(3u*K+2);
      vc[NV].osc.wave=vc[K].osc.wave;}
 for(b=0;b<4000;b++){ uint32_t n=rn(4);
  while(n--){ uint32_t o=rn(20);
   if(o<9){ uint32_t p,v,s; do{p=kit_par(1+rn(KIT_LEN-1));}while(p==PAR_MORPH_KIT_DEST);
     if(rn(2)){ uint32_t q; for(q=0;q<2000&&par_voice(p)!=K;q++)p=kit_par(1+rn(KIT_LEN-1)); }
     s=par_voice(p); v=rval(p); if((p>=PAR_WAVE_LFO1&&p<=PAR_WAVE_LFO6||p>=PAR_L2WAVE1&&p<PAR_L2WAVE1+6)&&(v==LFO_NOISE||v>=LFO_SMOOTH))v=0;
     if(s<6u&&s!=K){
       if((p>=PAR_RETRIGGER_LFO1&&p<=PAR_RETRIGGER_LFO6||p>=PAR_L2RTRG1&&p<PAR_L2RTRG1+6)&&v>6)v=0;
       if(p>=PAR_XSRC1&&p<PAR_XSRC1+6&&v==K+1)v=0;
       if((p>=PAR_RETRIGGER_LFO1&&p<=PAR_RETRIGGER_LFO6||p>=PAR_L2RTRG1&&p<PAR_L2RTRG1+6)&&v==K+1)v=0;
       if(!(F&1)&&(p>=PAR_AMOUNT_LFO1&&p<=PAR_AMOUNT_LFO6||p>=PAR_L2AMT1&&p<PAR_L2AMT1+6||p>=PAR_VELO_MOD_AMT_1&&p<=PAR_VELO_MOD_AMT_6))v=0;
       if(!(F&2)&&(p>=PAR_RND_FILTER1&&p<PAR_RND_FILTER1+6||p>=PAR_XMODE1&&p<PAR_XMODE1+6&&v==XM_FILTER))v=0;
       if((p>=PAR_TARGET_LFO1&&p<=PAR_TARGET_LFO6||p>=PAR_L2TGT1&&p<PAR_L2TGT1+6||p>=PAR_VEL_DEST_1&&p<=PAR_VEL_DEST_6||p>=PAR_VOICE_LFO1&&p<=PAR_VOICE_LFO6))v=(F&1)&&p>=PAR_VOICE_LFO1&&p<=PAR_VOICE_LFO6?s+1:(F&1)?XT_PAR[0]&&rn(2)?NUM_MOD_TARGETS+rn(4):0:0;
       if(K==0&&(p>=PAR_WAVE_LFO1&&p<=PAR_WAVE_LFO6||p>=PAR_L2WAVE1&&p<PAR_L2WAVE1+6)&&(v==LFO_NOISE||v>=LFO_SMOOTH))v=0;
       par_set(p,v);
     } else if(s>5u){ if(p==PAR_MC_SRC&&v==K+1)v=0; par_set(p,v); }
     else {
       if(!(F&4)&&p>=PAR_VOICE_LFO1&&p<=PAR_VOICE_LFO6)v=K+1;
       if(!(F&4)&&((p>=PAR_TARGET_LFO1&&p<=PAR_TARGET_LFO6)||(p>=PAR_VEL_DEST_1&&p<=PAR_VEL_DEST_6)||(p>=PAR_L2TGT1&&p<PAR_L2TGT1+6))&&par_voice(mod_dest(v,K))!=K)v=0;
       /* (not aimed at a knob that holds a voice's name or a target: moved, it names the old voice, as it should) */
       if(p>=PAR_TARGET_LFO1&&p<=PAR_TARGET_LFO6||p>=PAR_VEL_DEST_1&&p<=PAR_VEL_DEST_6||p>=PAR_L2TGT1&&p<PAR_L2TGT1+6){uint32_t d=mod_dest(v,K);
         if(d>=PAR_VEL_DEST_1&&d<=PAR_VEL_DEST_6||d>=PAR_RETRIGGER_LFO1&&d<=PAR_RETRIGGER_LFO6||d>=PAR_VOICE_LFO1&&d<=PAR_TARGET_LFO6||d>=PAR_WAVE_LFO1&&d<=PAR_WAVE_LFO6)v=0;}
       /* (names: 7, 8 are not the old engine's; a voice's own name is the new voice's) */
       if(p>=PAR_XSRC1&&p<PAR_XSRC1+6||p>=PAR_RETRIGGER_LFO1&&p<=PAR_RETRIGGER_LFO6||p>=PAR_L2RTRG1&&p<PAR_L2RTRG1+6){if(v>6)v=0;if(y&&v==K+1)v=NV+1;}
       if(y)sk_par_set_b(p,v);else par_set(p,v); } }
   else if(o<16){uint32_t t=rn(2)?K:rn(7); if(A3_ON(TRK_V(t))){a3_accent[TRK_V(t)]=rn(2);a3_owned[TRK_V(t)]=rn(2);} sk_trigger(t,1+rn(127),40+rn(48));}
   else if(o<17)voice_legato(rn(7),40+rn(48));
   else if(o<18)voice_hold(rn(7),rn(2));
   else if(o<19){ if((F&8)&&rn(5)==0){a3_machine(me,rn(2));snd_post_all();sk_all_b=1;} }
   else {uint32_t k=rn(20);a3_kn[me][k]=rn(A3K_MAX[k]+1u);} }
  eng_block(ml,mr);
 fwrite(capbuf_[me],1,128,f);if(K==5){fwrite(ml,1,128,f);fwrite(mr,1,128,f);}
 } return 0;}
