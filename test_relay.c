/* Use a fresh temporary spool, never a deployed host folder. */
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#define MAX_SCOREBOARD 16
#define MAX_EDICTS 64
#include "Quake/oasis_seat_types.h"
#include "Quake/oasis_seat.h"
#include "Quake/oasis_ranked.h"
enum {ss_active=1,ca_dedicated=2, SOLID_TRIGGER=1, DEAD_NO=0, svc_centerprint=5};
typedef struct {int free; struct { float health,deadflag,solid,origin[3],absmin[3],absmax[3]; const char *targetname; } v;} edict_t;
typedef struct {int active,spawned,netconnection,message; oq_seat oasis_seat; edict_t *edict;} client_t;
typedef struct {double time; int num_edicts;} vm;
static struct {vm qcvm;int state,active,loadgame,paused;const char *name;} sv;
static vm *qcvm=&sv.qcvm;
static struct {int state;} cls;
static struct {client_t clients[16];int maxclients;} svs;
static struct {int value;} deathmatch;
static edict_t entities[MAX_EDICTS];
static client_t *host_client;
static int64_t clock_ms=1700000000000LL;
#define EDICT_NUM(i) (&entities[i])
#define NUM_FOR_EDICT(p) ((int)((p)-entities))
#define PR_GetString(x) (x)
#define MSG_WriteByte(a,b) ((void)0)
#define MSG_WriteString(a,b) ((void)0)
#define oq_now_ms() clock_ms
#include "Quake/oasis_relay.h"
static void confirm(int progress)
{
    assert(oq_relays[0].worker);
    for(int i=0;i<1000 && oq_relays[0].worker;i++) {
        SDL_Delay(10);
        oq_relay_frame();
    }
    assert(!oq_relays[0].worker && svs.clients[0].oasis_seat.progress==progress);
    clock_ms+=1000;
}
int main(int argc,char **argv)
{
    SDL_SetMainReady();
    assert(SDL_Init(0)==0);
    cls.state=ca_dedicated;
    sv.state=ss_active;
    sv.active=svs.maxclients=1;
    sv.name="ordinary";
    assert(strstr(oq_link_route(),"Sprints"));
    assert(!strstr(oq_link_reminder(0),"Chapter"));
    sv.name="ow_relay";
    assert(strstr(oq_link_route(),"Next Steps"));
    assert(!strstr(oq_link_reminder(1),"Chapter"));
    qcvm->num_edicts=5;
    client_t *p=&svs.clients[0];
    p->active=p->spawned=p->netconnection=1;
    edict_t *player=p->edict=&entities[1],*cell=&entities[2],*socket=&entities[3],*gate=&entities[4];
    player->v.health=100;
    cell->v.targetname="ow_relay_cell";
    socket->v.targetname="ow_relay_socket";
    gate->v.targetname="ow_relay_exit";
    cell->v.solid=SOLID_TRIGGER;
    if(argc==2) {
        FILE *input=fopen(argv[1],"rb");
        assert(input);
        for(int n=2;n<=4;n++) {
            assert(fread(entities[n].v.absmin,sizeof(float),3,input)==3);
            assert(fread(entities[n].v.absmax,sizeof(float),3,input)==3);
        }
        assert(fgetc(input)==EOF);
        fclose(input);
        player->v.origin[0]=64;
        player->v.origin[2]=32;
    }
    assert(SV_OasisRelayTouch(player,gate));
    assert(!oq_relays[0].worker);
    strcpy(p->oasis_seat.avatar,"3ccf9111-ea21-49d8-9113-e0ebbec84a1c");
    p->oasis_seat.progress=1;
    assert(strstr(oq_link_reminder(0),"2/8"));
    clock_ms+=4000;
    assert(SV_OasisRelayTouch(player,socket) && !oq_relays[0].worker);
    clock_ms+=4000;
    assert(SV_OasisRelayTouch(player,cell) && oq_relays[0].hold.active);
    assert(strstr(oq_link_reminder(0),"Stay on"));
    assert(oq_relays[0].hold.active);
    player->v.origin[0]=220;
    oq_relay_frame();
    assert(!oq_relays[0].hold.active && !oq_relays[0].worker);
    player->v.origin[0]=argc==2?64:0;
    clock_ms+=3000;
    assert(SV_OasisRelayTouch(player,cell));
    sv.paused=1;
    clock_ms+=30000;
    oq_relay_frame();
    sv.paused=0;
    for(int i=1;i<=120;i++) {
        clock_ms+=1000;
        qcvm->time=i;
        oq_relay_frame();
        if(i<120) assert(!oq_relays[0].worker);
    }
    assert(SV_OasisRelayTouch(player,gate));
    assert(strstr(oq_link_reminder(0),"Saving"));
    confirm(2);
    assert(strstr(oq_link_reminder(0),"3/8"));
    assert(SV_OasisRelayTouch(player,socket));
    assert(strstr(oq_link_reminder(0),"Saving"));
    confirm(3);
    assert(strstr(oq_link_reminder(0),"4/8"));
    assert(SV_OasisRelayTouch(player,gate));
    assert(SV_OasisRelayTouch(player,gate));
    assert(strstr(oq_link_reminder(0),"Saving"));
    confirm(4);
    assert(strstr(oq_link_reminder(0),"5/8"));
    assert(strstr(oq_link_reminder(0),"Delta Labs"));
    assert(!SV_OasisRelayTouch(player,gate));
    svs.maxclients=2;
    assert(SV_OasisRelayTouch(player,gate));
    svs.maxclients=1;
    sv.state=0;
    assert(SV_OasisRelayTouch(player,gate));
    sv.state=ss_active;
    assert(!SV_OasisRelayTouch(player,gate));
    oq_relay_reset(0);
    SDL_Quit();
    return 0;
}
