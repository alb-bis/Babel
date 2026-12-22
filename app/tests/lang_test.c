/* SPDX-License-Identifier: GPL-3.0-only */
/* Stress test of the language: 20000 bars at five knob settings.
 * gcc -O2 -fsanitize=address,undefined -Iapp app/tests/lang_test.c -o lang_test && ./lang_test */
#include <stdio.h>
#include <assert.h>
#include "lang.h"
int main(void){
  int settings[5][4]={{35,60,50,50},{0,100,0,100},{100,100,100,100},{100,0,50,50},{10,100,50,100}};
  for(int s=0;s<5;s++){ lang_t g={0}; g.mutate=settings[s][0];g.contact=settings[s][1];g.memory=settings[s][2];g.prestige=settings[s][3];
    lang_reset(&g,12345u+s); event_t ev={0}; long sim=0,n=0;
    for(int b=0;b<20000;b++){ lang_bar(&g,&ev);
      for(int i=0;i<NS;i++){ speaker_t*p=&g.sp[i]; assert(p->n>=1&&p->n<=MAXW&&p->cur<p->n);
        word_t*w=&p->w[p->cur]; assert(w->n>=1&&w->n<=ROLE_MAX[i]);
        for(int k=0;k<w->n;k++){assert(w->s[k].c<NCONS&&w->s[k].v<NVOW&&w->s[k].step<16);} }
      if(b%50==0) for(int i=0;i<NS;i++)for(int j=i+1;j<NS;j++){sim+=similarity(&g.sp[i].w[g.sp[i].cur],&g.sp[j].w[g.sp[j].cur]);n++;}
    }
    printf("mutate %d contact %d memory %d prestige %d: gen %u, mean similarity %ld%%\n",g.mutate,g.contact,g.memory,g.prestige,g.gen,sim/n);
  }
  return 0; }
