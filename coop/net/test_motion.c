#include <assert.h>
#include "oso_motion.h"

static void test_input_focus(void)
{
    OsoInputFocus f={0};
    assert(oso_focus_sample(&f,17,1)==17);
    assert(oso_focus_notice(&f,OSO_BACKGROUND|OSO_FOCUS_LOST));
    assert(!oso_focus_sample(&f,17,1));
    assert(!oso_focus_notice(&f,OSO_BACKGROUND));
    assert(!oso_focus_sample(&f,0,1)); /* no background rearm */
    assert(!oso_focus_notice(&f,0));
    assert(!oso_focus_sample(&f,0,0)); /* DirectInput reacquisition failed */
    assert(!oso_focus_sample(&f,17,1)); /* both still held */
    assert(!oso_focus_sample(&f,0,0)); /* invalid tab is not a release */
    assert(oso_focus_sample(&f,1|32,1)==32); /* new action, movement held */
    assert(oso_focus_sample(&f,17,1)==16); /* jump rearmed independently */
    assert(!oso_focus_sample(&f,0,1));
    assert(oso_focus_sample(&f,17,1)==17);
    assert(oso_focus_notice(&f,OSO_FOCUS_LOST)); /* fast task switch */
    assert(!oso_focus_sample(&f,17,1));
    assert(!oso_focus_sample(&f,0,1));
    assert(!oso_focus_sample(&f,65535u,0)); /* invalid input cannot submit held bits */
    assert(oso_focus_sample(&f,65535u,1)==32767u);
}

static void test_jump_pace(void)
{
    OsoJumpPace p={0};
    p.source=100;
    assert(oso_jump_fresh(&p,145,150));
    assert(!oso_jump_fresh(&p,146,150)); /* outside relay history */
    assert(!oso_jump_fresh(&p,100,151)); /* stopped local input */
    assert(!oso_jump_fresh(&p,99,1));    /* future sample */
    assert(oso_control_source(120,250,100)==120);
    assert(!oso_control_source(120,251,100));  /* loading, local steps continue */
    assert(oso_control_source(120,10,UINT32_MAX-90)==120);
    assert(!oso_control_source(120,80,UINT32_MAX-90));
    p.source=oso_control_source(120,500,100);
    assert(!oso_jump_fresh(&p,121,1)); /* fresh WORLD cannot resurrect stalled input */
    p.source=oso_control_source(121,501,501);
    assert(oso_jump_fresh(&p,121,0));

    /* A one-step shot while moving cannot starve the next jump. Only
       transitions trigger early packets, never steering or held charge. */
    assert(oso_input_due(&p,100,50,8,1));
    assert(oso_input_due(&p,101,100,8|32,1));
    assert(!oso_input_due(&p,102,101,4|32,1));
    assert(oso_input_due(&p,103,101,4,1));
    assert(!oso_input_due(&p,104,103,4|32,1));
    assert(oso_input_due(&p,105,103,8|16|32,1));
    assert(!oso_input_due(&p,106,105,16,1));
    assert(oso_input_due(&p,118,105,4,1));
    assert(!p.actions);
    assert(!oso_input_due(&p,119,118,4,1));

    /* Rate limited presses are never replayed after the newer release.
       Keep the budget even if the actor or level changes. */
    assert(!oso_input_due(&p,133,118,16,1));
    oso_jump_invalidate(&p);
    assert(!oso_jump_fresh(&p,110,1));
    assert(!oso_input_due(&p,134,118,16,1));
    assert(!oso_input_due(&p,152,118,0,1));
    assert(!oso_input_due(&p,153,118,16,0)); /* legacy or suspended */
    assert(oso_input_due(&p,168,118,0,0));   /* idle heartbeat */
    assert(oso_input_due(&p,169,168,16,1));
    oso_jump_invalidate(&p);
    assert(!p.actions && !p.source);
    assert(!oso_input_due(&p,170,169,0,0));

    /* The Windows millisecond clock wraps. */
    p=(OsoJumpPace){0};
    assert(oso_input_due(&p,UINT32_MAX-12,UINT32_MAX-20,16,1));
    assert(oso_input_due(&p,3,UINT32_MAX-12,0,1));
    assert(!oso_input_due(&p,12,3,16,1));
    assert(oso_input_due(&p,37,3,16,1));
}

static int record(OsoInputHistory *h, unsigned long seq, unsigned mask)
{
    OsoInputTrace t={0};
    t.step=seq*2;
    oso_trace_queue(&t,14,seq,mask,h->tick,h->epoch,h->tick);
    assert(oso_trace_written(&t,14));
    return oso_history_written(h,&t);
}

static void test_input_history(void)
{
    OsoInputTrace t={0};
    OsoInputHistory h={0};
    OsoSentInput match;
    float p[3]={0};
    assert(!record(&h,1,1)); /* no playable origin */
    assert(!oso_history_frame(&h,2,100,p,0,0,&match));
    t.step=7;
    oso_trace_queue(&t,14,1,8,100,2,100);
    assert(!oso_trace_written(&t,13));
    ++t.step;
    assert(!oso_history_written(&h,&t));
    assert(oso_trace_written(&t,5));
    assert(oso_history_written(&h,&t) && h.inputs[0].step==7);
    assert(record(&h,2,18) && record(&h,3,2));
    assert(!record(&h,4,32768)); /* pause vote */
    assert(!oso_history_frame(&h,2,101,p,2,2,&match)); /* wrong mask */
    assert(!oso_history_frame(&h,2,102,p,4,18,&match)); /* unsent */
    assert(h.count==3);
    assert(oso_history_frame(&h,2,103,p,2,18,&match)==2);
    assert(match.seq==2 && match.mask==18 && match.tick==100);
    assert(h.count==1 && h.inputs[0].seq==3);
    assert(!oso_history_frame(&h,2,104,p,2,18,&match)); /* repeated */
    p[2]=8.0f;
    assert(oso_history_frame(&h,2,105,p,3,2,&match)==1 && h.count==0);

    /* A warp in the same epoch drops both a pending command and one
       partially written on the previous side of the discontinuity. */
    assert(record(&h,4,2));
    oso_trace_queue(&t,14,5,16,105,2,105);
    assert(!oso_trace_written(&t,12));
    p[0]=8.01f;
    assert(!oso_history_frame(&h,2,106,p,4,2,&match) && !h.count);
    assert(oso_trace_written(&t,2) && !oso_history_written(&h,&t));
    oso_trace_queue(&t,14,6,16,106,2,105); /* stale capture with newer send tick */
    assert(oso_trace_written(&t,14) && !oso_history_written(&h,&t));
    assert(record(&h,7,8));
    assert(!oso_history_frame(&h,3,107,p,7,8,&match) && !h.count); /* map */
    assert(record(&h,8,0));
    assert(!oso_history_frame(&h,3,109,p,8,0,&match) && !h.count); /* gap */
    assert(record(&h,9,1));
    oso_history_reset(&h); /* connection, menu, death, scene or missing pair */
    assert(!oso_history_frame(&h,3,110,p,9,1,&match) && !h.count);

    for (unsigned i=1;i<=OSO_HISTORY_CAPACITY+1;i++) assert(record(&h,i,4));
    assert(h.count==OSO_HISTORY_CAPACITY && h.inputs[0].seq==2);
    assert(!oso_history_frame(&h,3,111,p,1,4,&match)); /* evicted */
    for (unsigned n=112;n<=155;n++) assert(!oso_history_frame(&h,3,n,p,0,0,&match));
    assert(h.count==OSO_HISTORY_CAPACITY);
    assert(!oso_history_frame(&h,3,156,p,2,4,&match) && !h.count); /* expired */
}

static void test_preview(void)
{
    OsoPreview p={0};
    OsoInputHistory h={0};
    OsoSentInput m;
    float host[3]={5.0f,-1,2};
    float local[3]={5.125f,-1,2};
    int hero=1,other=2;
    /* A real idle receipt anchors the first guest steering step even
       before the next heartbeat has been transmitted. */
    assert(!oso_history_frame(&h,2,100,host,0,0,&m));
    assert(record(&h,1,0));
    assert(oso_history_frame(&h,2,101,host,1,0,&m));
    oso_preview_frame(&p,&h,1,0,&m,0);
    assert(!oso_preview_step(&p,&hero,10,3,0,host));
    assert(oso_preview_step(&p,&hero,10,4,1,local));
    assert(p.x==0.0625f && p.y==0 && p.count==1 && p.ack.step==2);
    assert(record(&h,2,1));
    assert(!oso_history_frame(&h,2,102,host,1,0,&m));
    oso_preview_frame(&p,&h,1,0,NULL,0);
    assert(oso_preview_step(&p,&hero,10,5,1,local));
    assert(p.x==0.21875f && p.count==2 && p.continuous);
    host[0]=5.25f;
    assert(oso_history_frame(&h,2,103,host,2,1,&m));
    oso_preview_frame(&p,&h,2,1,&m,0);
    assert(oso_preview_step(&p,&hero,10,6,1,local));
    /* Target = .25, world-space carry = .21875 + .125 - .25.
       The prior offset must not be added on top of the host's .25. */
    assert(p.x==0.171875f && p.ack.step==4 && p.count==2 && p.continuous);
    assert(p.deltas[0].step==5 && p.base[0]==host[0]);
    local[0]=5.5f; local[1]=-0.75f;
    for (unsigned i=7;i<=16;i++) {
        assert(oso_preview_step(&p,&hero,10,i,9,local));
        assert(p.x>0 && p.y>0 && p.x+p.y<=0.500001f && p.count<=12);
        if (i==7) assert(p.count==3 && p.deltas[0].mask==1 && p.deltas[2].mask==9);
    }
    OsoPreview saved=p;
    assert(!oso_preview_step(&p,&hero,10,17,9,local) && !p.tick); /* stalled */
    saved.ack.step=15;
    p=saved;
    assert(!oso_preview_step(&p,&hero,10,17,0,local) && !p.count && !p.x); /* release */
    p=saved;
    assert(!oso_preview_step(&p,&hero,11,17,9,local) && !p.x); /* reused handle */
    p=saved;
    assert(!oso_preview_step(&p,&other,10,17,9,local) && !p.y);
    p=saved;
    assert(!oso_preview_step(&p,NULL,10,17,9,local) && !p.tick); /* disallowed state */
    p=saved;
    assert(!oso_preview_step(&p,&hero,10,17,17,local) && !p.tick); /* jump */
    p=saved;
    assert(!oso_preview_step(&p,&hero,10,17,3,local) && !p.tick); /* opposing keys */
    p=saved;
    local[2]=6;
    assert(!oso_preview_step(&p,&hero,10,17,9,local) && !p.tick);
    ++h.tick;
    p=saved;
    oso_preview_frame(&p,&h,2,9,NULL,0);
    assert(!p.tick); /* conflicting duplicate */
    p=saved;
    oso_preview_frame(&p,&h,3,1,NULL,0);
    assert(!p.tick); /* receipt outside history */
    p=saved;
    h.position[1]+=1;
    oso_preview_frame(&p,&h,2,1,NULL,0);
    assert(!p.tick); /* even a short warp snaps */
    p=saved;
    h.position[1]-=1;
    ++h.epoch;
    oso_preview_frame(&p,&h,2,1,NULL,0);
    assert(!p.tick); /* another map */
    p=saved;
    --h.epoch; ++h.tick;
    oso_preview_frame(&p,&h,2,1,NULL,0);
    assert(!p.tick); /* interrupted snapshot stream */
}

static void test_reconciliation_guards(void)
{
    int hero=1;
    float host[3]={10,12,2}, before[3]={10.125f,12,2};
    OsoSentInput m={1,100,2,1};
    OsoInputHistory h={0};
    OsoPreview p={0};
    h.since=100; h.tick=101; h.epoch=4;
    memcpy(h.position,host,sizeof host);
    oso_preview_frame(&p,&h,1,1,&m,0);
    assert(!oso_preview_step(&p,&hero,7,3,1,before) && !p.count);
    assert(oso_preview_step(&p,&hero,7,4,1,before) && p.count==1 && !p.continuous);
    OsoPreview saved=p;
    assert(!oso_preview_step(&p,&hero,7,5,2,before) && !p.count && !p.x); /* reversal */
    p=saved;
    assert(!oso_preview_step(&p,&hero,8,5,1,before) && !p.tick); /* same pointer, new lease */
    assert(!oso_preview_step(&p,&hero,8,6,1,before));
    p=saved;
    assert(!oso_preview_step(&p,&hero,7,6,1,before) && !p.tick); /* skipped guest step */
    p=saved;
    h.position[0]+=0.4f;
    h.tick++;
    oso_preview_frame(&p,&h,1,1,NULL,0);
    h.position[0]+=0.4f;
    h.tick++;
    oso_preview_frame(&p,&h,1,1,NULL,0);
    assert(p.tick && !oso_preview_step(&p,&hero,7,5,1,before) && !p.tick); /* net warp */
    p=saved;
    before[1]=100001;
    assert(!oso_preview_step(&p,&hero,7,5,1,before) && !p.tick);
    assert(!oso_history_frame(&h,4,104,before,1,1,&m) && !h.tick);
    p=saved;
    h.tick=102; h.epoch=4; h.since=101;
    memcpy(h.position,host,sizeof host);
    oso_preview_frame(&p,&h,1,1,NULL,0);
    assert(!p.tick); /* pre-reset anchor */
    h.since=100; h.tick=146;
    oso_preview_frame(&p,&h,1,1,&m,0);
    assert(!p.tick); /* expired command */
}

static void test_air_preview(void)
{
    /* P2 STATE positions in traversal-m3i25vrg, Learn_10 ticks 7073-77.
       Replay native travel one sample ahead, with synthetic receipts. */
    const float path[][3]={
        {-56.7101212f,292.984955f,-26.392746f},
        {-56.7138214f,292.96875f,-26.1927471f},
        {-56.7207222f,292.938354f,-25.9927464f},
        {-56.730423f,292.895569f,-25.7927437f},
        {-56.7426224f,292.84198f,-25.592741f}
    };
    OsoMotion keys={0};
    OsoPreview p={0};
    OsoSentInput m;
    OsoInputHistory h={0};
    int hero=1;
    assert(oso_motion_decode(&keys,"KEYS 7074 0 26 0 0 49057 63177 38594 38594 7 262145 14 12",7073));
    assert(!oso_history_frame(&h,2,7073,path[0],0,0,&m));
    assert(record(&h,1,26));
    assert(oso_history_frame(&h,2,7074,path[1],1,26,&m));
    oso_preview_frame(&p,&h,1,keys.keys[1],&m,keys.anim[1]);
    assert(p.airborne && !oso_preview_step(&p,&hero,9,3,26,path[1]));
    assert(!oso_history_frame(&h,2,7075,path[2],1,26,&m));
    oso_preview_frame(&p,&h,1,26,NULL,262145);
    assert(oso_preview_step(&p,&hero,9,4,26,path[2]));
    assert(p.z>0.0999f && p.z<0.1001f && p.x<0 && p.y<0);
    assert(record(&h,2,26));
    assert(oso_history_frame(&h,2,7076,path[3],2,26,&m));
    oso_preview_frame(&p,&h,2,26,&m,262146);
    assert(oso_preview_step(&p,&hero,9,5,26,path[3]));
    assert(p.z>0.1499f && p.z<0.1501f && p.count==1 && p.deltas[0].step==5);
    OsoPreview saved=p;
    assert(oso_preview_step(&p,&hero,9,6,16,path[4]));
    assert(!p.x && !p.y && p.z>0 && p.z<=p.rise);
    for (unsigned step=7;step<=16;++step) {
        assert(oso_preview_step(&p,&hero,9,step,0,path[4]));
        assert(p.z<=p.rise && !p.x && !p.y);
    }
    assert(!oso_preview_step(&p,&hero,9,17,0,path[4]) && !p.tick);
    p=saved;
    assert(!oso_preview_step(&p,&hero,10,6,26,path[4]) && !p.tick);
    p=saved;
    assert(!oso_preview_step(&p,&hero,9,6,32,path[4]) && !p.tick);
    p=saved;
    assert(!oso_preview_step(&p,&hero,9,6,0,path[2]) && !p.z); /* local descent */
    p=saved;
    ++h.tick;
    oso_preview_frame(&p,&h,2,26,NULL,262146);
    assert(!p.rise && !p.z); /* flat host in coalesced read */
    assert(!oso_preview_step(&p,&hero,9,6,0,path[4]) && !p.z);
    p=saved;
    oso_preview_frame(&p,&h,2,26,NULL,0); /* missing clip with jump held */
    assert(!p.tick && !p.z);
    p=saved;
    h.position[2]+=0.3f;
    oso_preview_frame(&p,&h,2,26,NULL,262146);
    assert(!p.tick && !p.z);

    /* Water_10 late-position-97um85vl, P1 release at tick 356. */
    float z[]={-71.1780243f,-70.9780273f,-70.7863617f,-70.6030273f};
    float point[3]={-134.334808f,-212.381882f,z[0]};
    oso_history_reset(&h);
    assert(!oso_history_frame(&h,3,354,point,0,0,&m) && record(&h,1,16));
    point[2]=z[1];
    assert(oso_history_frame(&h,3,355,point,1,16,&m));
    oso_preview_frame(&p,&h,1,16,&m,262151);
    assert(!oso_preview_step(&p,&hero,7,4,16,point));
    assert(record(&h,2,0));
    point[2]=z[2];
    assert(oso_history_frame(&h,3,356,point,2,0,&m));
    oso_preview_frame(&p,&h,2,0,&m,262151);
    assert(oso_preview_step(&p,&hero,7,5,0,point) && p.z>0.095f && p.z<0.096f);
    point[2]=z[3];
    assert(!oso_history_frame(&h,3,357,point,2,0,&m));
    oso_preview_frame(&p,&h,2,0,NULL,262152);
    assert(oso_preview_step(&p,&hero,7,6,0,point) && p.z>0.139f && p.z<0.140f);
    ++h.tick;
    oso_preview_frame(&p,&h,2,0,NULL,196609);
    assert(!p.z && !p.airborne && !p.actor && !p.count); /* landing */
    assert(!oso_preview_step(&p,&hero,7,7,1,point));
}

static void test_descent(void)
{
    /* Morb_00 P2, jump-f3d0f1mx. STATE ticks 413-417 and 421-424.
       Supply synthetic ACK timing and two-tick delivery bursts. */
    int hero=1;
    OsoPreview p={0};
    OsoInputHistory h={0};
    OsoSentInput m={1,412,2,0};
    float before[3]={27.632967f,-446.201874f,-97.1121368f};
    h.since=412; h.tick=413; h.epoch=3;
    memcpy(h.position,before,sizeof before);
    h.position[2]=-97.1038055f;
    oso_preview_frame(&p,&h,1,0,&m,393227);
    assert(!oso_preview_step(&p,&hero,9,3,0,before));
    h.position[2]=-97.2010269f;
    ++h.tick;
    oso_preview_frame(&p,&h,1,0,NULL,393227);
    OsoPreview single=p;
    assert(!oso_preview_step(&single,&hero,9,4,0,before) && !single.z);
    h.position[2]=-97.3093567f;
    ++h.tick;
    oso_preview_frame(&p,&h,1,0,NULL,393228);
    OsoPreview burst=p;
    assert(oso_preview_step(&p,&hero,9,4,0,before));
    assert(p.z>0.1027f && p.z<0.1029f && p.z<=p.drop && !p.rise);
    assert(h.position[2]+p.z<=-97.2010269f); /* inside the final segment */
    before[2]=-97.317688f;
    assert(!oso_preview_step(&p,&hero,9,5,0,before) && !p.z && !p.drop);
    assert(!oso_preview_step(&burst,&hero,9,4,0,burst.base) && !burst.z);
    h.position[2]=-97.4288025f;
    ++h.tick;
    oso_preview_frame(&p,&h,1,0,NULL,393228);
    h.position[2]=-97.5593567f;
    ++h.tick;
    oso_preview_frame(&p,&h,1,0,NULL,393229);
    burst=p;
    ++h.tick; /* a flat host sample inside the read retires both drops */
    oso_preview_frame(&p,&h,1,0,NULL,393229);
    assert(!oso_preview_step(&p,&hero,9,6,0,before) && !p.z);
    ++h.tick;
    oso_preview_frame(&p,&h,1,0,NULL,196609);
    assert(!p.airborne && !p.actor && !p.z);
    assert(!oso_preview_step(&burst,&hero,10,6,0,before) && !burst.tick);

    p=(OsoPreview){0};
    h.tick=421; h.position[2]=-98.1926804f;
    oso_preview_frame(&p,&h,1,0,&m,524290);
    before[2]=-98.2010117f;
    assert(!oso_preview_step(&p,&hero,9,7,0,before));
    ++h.tick; h.position[2]=-98.3787918f;
    oso_preview_frame(&p,&h,1,0,NULL,524290);
    ++h.tick; h.position[2]=-98.5760117f;
    oso_preview_frame(&p,&h,1,0,NULL,524291);
    burst=p;
    assert(oso_preview_step(&p,&hero,9,8,0,before) && p.z>0.19f && p.z<=0.20f);
    ++h.tick; h.position[2]=-98.7843399f;
    oso_preview_frame(&burst,&h,1,0,NULL,524291);
    assert(!oso_preview_step(&burst,&hero,9,8,0,before) && !burst.tick); /* net warp */
}

static void test_ground_turns(void)
{
    /* P1 from jitter-n3buoh2x, repeated tick 470 on release, steps 450-451. */
    int hero=1;
    float base[3]={25.5494194f,-446.383331f,-101.625992f};
    float coast[3]={25.4996204f,-446.515656f,-101.625992f};
    OsoPreview p={0};
    p.ack=(OsoSentInput){194,460,440,2};
    p.tick=470; p.epoch=4; p.generation=3; p.actor=&hero; p.step=450;
    p.x=-0.0782641545f; p.y=-0.256455988f; p.mask=2; p.count=1;
    p.deltas[0]=(OsoLocalDelta){450,-0.054554f,-0.144989f,2};
    memcpy(p.host,base,sizeof base);
    memcpy(p.base,base,sizeof base);
    OsoPreview saved=p;
    assert(oso_preview_step(&p,&hero,3,451,0,coast));
    assert(!p.count && !p.mask && p.braking && p.x==saved.x*0.5f && p.y==saved.y*0.5f);
    assert(!oso_preview_step(&p,&hero,3,452,0,coast) && !p.braking && !p.x && !p.y);
    p=saved;
    p.host[0]+=0.125f;
    assert(!oso_preview_step(&p,&hero,3,451,0,coast) && !p.x); /* moved away */
    p=saved;
    p.host[1]-=0.375f;
    assert(!oso_preview_step(&p,&hero,3,451,0,coast)); /* overshot */
    p=saved;
    p.host[0]-=0.03125f;
    p.host[1]-=0.125f;
    assert(oso_preview_step(&p,&hero,3,451,0,coast));
    assert(p.x==(saved.x+0.03125f)*0.5f && p.y==(saved.y+0.125f)*0.5f);
    p=saved;
    p.ack.mask=0;
    assert(!oso_preview_step(&p,&hero,3,451,0,coast)); /* neutral receipt */
    p=saved;
    p.ack.step=444;
    assert(!oso_preview_step(&p,&hero,3,451,1,coast) && !p.count);
    assert(!oso_preview_step(&p,&hero,3,452,1,coast) && !p.count); /* still coasting */
    float reversed[3]={base[0]+0.0625f,base[1]+0.125f,base[2]};
    assert(oso_preview_step(&p,&hero,3,453,1,reversed) && !p.continuous && p.count==1);
    assert(p.x==0.03125f && p.y==0.0625f && !p.turn_x && !p.turn_y);
    p=saved;
    assert(oso_preview_step(&p,&hero,3,451,2,reversed)); /* same key, different world direction */
    assert(p.x==0.03125f && p.y==0.0625f && p.count==1 && !p.continuous);
}

int main(void)
{
    test_input_focus();
    test_jump_pace();
    test_input_history();
    test_preview();
    test_air_preview();
    test_descent();
    test_ground_turns();
    test_reconciliation_guards();
    OsoMotion a={0}, b={0};
    assert(oso_motion_decode(&a,"KEYS 2 0 1 32 32767 0 1 2 65536 0 4 5 4294967295",1));
    assert(!oso_motion_decode(&a,"KEYS 3 0 0 0 32768",1));
    assert(!oso_motion_decode(&a,"KEYS 3 -1 0 0 0",1));
    assert(!oso_motion_decode(&a,"KEYS 3 0 0 0 0 0 0 0 65537",1));
    assert(!oso_motion_decode(&a,"KEYS 3 0 0 0 0 0 0 0 0 0 0 0 4294967296",1));
    assert(!oso_motion_decode(&a,"KEYS 3 0 0 0 0 0",1));
    assert(oso_motion_decode(&a,"KEYS 1 1 2 3 4",1));
    oso_motion_commit(&b,&a,2,13);
    assert(b.keys[1]==0 && b.yaw[1]==0 && b.anim[1]==0);
    assert(b.keys[3]==32767 && b.yaw[3]==65536 && b.anim[3]==UINT32_MAX);
    oso_motion_commit(&b,&a,3,15);
    assert(!b.tick && !b.keys[3] && !b.anim[3]);
    OsoSample pending={0};
    assert(oso_sample_decode(&pending,"SAMPLE 11 4",10,5));
    assert(!oso_sample_commit(&pending,10));
    assert(!oso_sample_decode(&pending,"SAMPLE 12 6",10,5));
    assert(!oso_sample_decode(&pending,"SAMPLE 12 -1",10,5));
    assert(!oso_sample_decode(&pending,"SAMPLE 12 2x",10,5));
    assert(!oso_sample_decode(&pending,"SAMPLE 4294967296 1",10,5));
    assert(!oso_sample_decode(&pending,"SAMPLE 12 2147483648",10,UINT32_MAX));
    assert(oso_sample_decode(&pending,"SAMPLE 11 2",11,5));
    assert(oso_sample_commit(&pending,11)==4);
    assert(!oso_sample_commit(&pending,12));
    assert(oso_sample_decode(&pending,"SAMPLE 13 0",11,5));
    assert(!oso_sample_commit(&pending,13));
    OsoInputTrace t={0};
    assert(!oso_trace_written(&t,8)); /* subscription only */
    oso_trace_queue(&t,16,5,8,90,2,90);
    assert(!oso_trace_written(&t,15));
    assert(!oso_trace_ack(&t,5,2));
    assert(oso_trace_written(&t,5)); /* newline plus part of NAME */
    assert(t.seq==5 && t.mask==8 && t.tick==90 && t.queued_epoch==2);
    assert(!oso_trace_written(&t,4));
    oso_trace_queue(&t,14,6,0,92,2,92);
    assert(oso_trace_written(&t,14));
    assert(oso_trace_ack(&t,5,2) && t.latest==6);
    assert(!oso_trace_ack(&t,5,2)); /* held input */
    assert(!oso_trace_ack(&t,7,2));
    assert(!oso_trace_ack(&t,6,3)); /* stale across transfer */
    oso_trace_queue(&t,14,7,0,96,3,96);
    assert(oso_trace_written(&t,14));
    assert(!oso_trace_ack(&t,6,3));
    assert(oso_trace_ack(&t,7,3));
    t=(OsoInputTrace){0}; /* reconnected, new local sequence */
    assert(!oso_trace_ack(&t,7,3));
    oso_trace_queue(&t,14,1,16,110,4,110);
    assert(oso_trace_written(&t,14) && oso_trace_ack(&t,1,4));
    return 0;
}
