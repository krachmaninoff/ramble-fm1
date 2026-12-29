#pragma once
/* Original oscillator models. No samples or external instrument ROMs.
   A sustained note keeps all phases when the next pitch arrives. */
static float saturate(float x){return x/(1+(x<0?-x:x));}
static float ensemble(Head *h,const uint8_t *k){
    int id=tone_id(h->tone),gate=(h->tone.sound>>4)&3,cycle=h->tone.sound>>6;
    float color=k[0]*(1.f/127),depth=k[1]*(1.f/127),rate=h->rate;
    int tape=id>=TAPE_STR&&id<=TAPE_FL;
    h->slow=phase_wrap(h->slow+.67f/RATE);
    float slow=wave(h->slow);
    float flutter=0;
    if(tape||id==ONDES||id==RHODES){
        h->flutter=phase_wrap(h->flutter+(5.32f+slow*.32f)/RATE);
        flutter=wave(h->flutter);
    }
    h->motion=phase_wrap(h->motion+project.bpm*(1<<cycle)*(1.f/(RATE*480)));
    float tide=wave(h->motion),gain=gate==LOOP_MODE?.62f+.38f*tide:1;
    if(id==RHODES)h->hammer*=.99948f;
    if(tape){
        /* A hit has an eight second strip. Pad and Loop use a circulating
           transport without a finite tail or an oscillator restart. */
        float sag=0;
        if(!gate&&h->played>7*RATE){
            sag=(h->played-7*RATE)*(1.f/RATE);if(sag>=1){h->env=0;return 0;}
            gain*=1-smooth(sag);
        }
        rate*=1+depth*(.008f*slow+.004f*flutter)-sag*sag*(.09f-.018f*flutter);
        gain*=1+depth*(.035f*slow+.026f*flutter);
    }else if(id==ONDES){
        rate*=1+.019f*flutter*depth*h->attack;
    }else if(id==ARP_UP||id==ARP_DN){
        static const float ratios[4][4]={{1,1.498307f,2,2.99661f},{1,1.189207f,1.498307f,2},
                                         {1,1.259921f,1.498307f,2},{1,1.33484f,1.498307f,2}};
        float step=h->motion*16;int n=(int)step;float u=step-n;
        rate*=ratios[h->tone.phrase>>6][id==ARP_UP?n&3:3-(n&3)];
        gain*=(1-u)*((u<.04f)?u*25:1);
    }
    h->attack+=(1-h->attack)*(tape?.00085f:id==ONDES?.0012f:(1-h->decay)*2);
    if(!gate&&!tape){h->env*=h->decay;if(h->env<.0005f)h->env=0;}
    gain*=h->attack*h->env;
    h->osc=phase_wrap(h->osc+rate);
    static const float ratio[]={2,.991f,1.501f,2.007f,1.002f,2.005f,1.499f,.502f,
                                2,3,1.005f,2.008f,.995f,2.001f,2.005f,2};
    h->mod=phase_wrap(h->mod+rate*ratio[id-16]);
    h->satellite=phase_wrap(h->satellite+rate*(id==RHODES?5.13f:1.003f+.003f*slow));
    float p=h->osc,x=wave(p),y=wave(h->mod),z=wave(h->satellite),saw=p*2-1;
    float tri=1-2*(saw<0?-saw:saw),v;
    switch(id){
    case DEEP_BASS:v=1.16f*x+.35f*color*y+.14f*tri;break;
    case REESE:{
        float twin=saw+h->mod+h->satellite-1;
        h->filter+=(.015f+.28f*color)*(twin-h->filter);v=.78f*x+saturate(2*h->filter);break;
    }
    case FOLD_BASS:v=.72f*x+.85f*wave(phase_wrap(p+color*.43f*y*h->env));break;
    case SLAB:v=1.42f*saturate((x+.38f*tri+color*.42f*y)*(2+color*4));break;
    case HALO:v=.56f*x+.35f*y+.28f*wave(phase_wrap(h->satellite+color*.18f*tide));break;
    case TIDAL:v=.71f*wave(phase_wrap(p+(.16f+.12f*tide)*color*y))+.45f*z;break;
    case DRONE:v=.58f*x+.51f*y+(.29f+color*.2f*slow)*z;break;
    case DARK:v=.61f*x+.64f*y+.32f*wave(phase_wrap(h->satellite+color*.22f*slow));break;
    case ARP_UP:case ARP_DN:v=.75f*x+.42f*color*y+.26f*tri;break;
    case BOWED:{
        float hair=saw+h->mod+h->satellite-1;
        h->filter+=(.035f+.24f*color)*(hair-h->filter);v=.8f*h->filter+.39f*tri+.12f*z;break;
    }
    case RHODES:{
        float tine=wave(phase_wrap(p+color*(.032f+.13f*h->hammer)*y));
        v=(tine+.12f*y*color+.37f*z*h->hammer)*(.94f+.06f*flutter);break;
    }
    case TAPE_STR:v=.42f*(saw+2*h->mod-1)+.32f*z+.25f*tri;break;
    case TAPE_AH:v=.54f*x+.31f*y+.18f*wave(phase_wrap(p+h->mod))+.27f*z;break;
    case TAPE_FL:v=.92f*x+.13f*y+.09f*z+.07f*flutter*tri;break;
    default: /* Ondes: independent expression, vibrato and legato slide. */
        h->expression+=.001f*(k[3]*(1.f/127)-h->expression);
        v=x*(1-.46f*color)+(.58f*tri+.18f*y)*color+color*.18f*h->expression*wave(phase_wrap(p+h->mod));break;
    }
    if(tape){
        h->filter+=(.08f+.44f*color)*(v-h->filter);v=1.35f*saturate(1.7f*h->filter);
    }
    int chord=h->tone.phrase>>6;
    if(chord&&id!=ARP_UP&&id!=ARP_DN){
        h->lower=phase_wrap(h->lower+rate*(chord==1?1.189207f:chord==2?1.259921f:1.33484f));
        h->upper=phase_wrap(h->upper+rate*1.498307f);
        v=.61f*v+.36f*(wave(h->lower)+wave(h->upper));
    }
    return v*gain*(.18f/127);
}
