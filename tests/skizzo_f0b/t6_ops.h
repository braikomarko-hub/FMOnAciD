/* SkiZzo F0b, test 6: random things done to the six old voices, the same for a seed: parameters, hits, locks, morph, kits,
 * the rumble, Drum 1-3 turned 303 and back. Written by Claude (Anthropic), the independent review of F0b. */
static uint32_t R=1; static uint32_t rn(uint32_t n){R^=R<<13;R^=R>>17;R^=R<<5;return (R>>5)%n;}
static uint32_t rpar(void){uint32_t p;do p=kit_par(1+rn(KIT_LEN-1));while(!par_sound(p)||(p==PAR_MORPH_KIT_DEST));return p;}
static uint32_t rval(uint32_t p){uint32_t m=p<NUM_PARAMS?par_max(p):par_max_k(p);return rn(m+1);}
static void ops(uint32_t b)
{
  uint32_t n=rn(4),t;
  while(n--) switch(rn(40)){
  case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
  case 10: case 11: { uint32_t p=rpar(); par_set(p,rval(p)); break; }
  case 12: case 13: case 14: case 15: case 16: case 17: case 18: t=rn(7); if(t<3&&a3_on[t]){a3_accent[t]=rn(2);a3_owned[t]=rn(2);} voice_trigger(t,1+rn(127),40+rn(48)); break;
  case 19: voice_legato(rn(7),40+rn(48)); break;
  case 20: case 21: voice_hold(rn(7),rn(2)); break;
  case 22: if(rn(4)==0) a3_machine(rn(3),rn(2)); break;
  case 23: if(rn(12)==0) kit_factory_load(rn(FACTORY_NKITS)); break;
  case 24: if(rn(6)==0) kit_factory_morph(rn(FACTORY_NKITS)); break;
  case 25: kit_set_morph(rn(3)?0:rn(256)); break;
  case 26: case 27: case 28: case 29: case 30: { uint16_t c[8]; uint8_t v[8]; uint32_t i,k=rn(9); t=rn(7);
     for(i=0;i<k;i++){ if(rn(4)==0){c[i]=A3_LK+rn(20);v[i]=rn(128);} else if(rn(5)==0){c[i]=RK_LK+1+rn(RK_N-1);v[i]=rn(128);} else {uint32_t p=rpar(); c[i]=par_to_autodest(p); v[i]=rval(p);} }
     auto_step(t,k,c,v); break; }
  case 31: if(rn(8)==0) auto_clear_all(); break;
  case 32: { uint32_t k=rn(RK_N); rk[k]=rn(RK_MAX[k]+1u); if(k==0&&rn(2))rk[0]=1; rk_sync(); break; }
  case 33: a3_kn[rn(3)][rn(20)]=rn(2); break;
  case 34: { uint32_t k=rn(20); a3_kn[rn(3)][k]=rn(A3K_MAX[k]+1u); break; }
  case 35: kit_stash(rn(65)); break;
  case 36: if(rn(6)==0) kit_unstash(rn(65)); break;
  case 37: if(rn(6)==0) morph_swap(); break;
  }
  (void)b;
}
