"""Pass the built RoundInterop DLL followed by cc (or zig cc on Windows)."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

q = Path(__file__).resolve().parent / "Quake"
host = (q / "host.c").read_text()
def definition(signature):
    match = re.search(r"^" + re.escape(signature) + r"\s*\(", host, re.MULTILINE)
    if not match:
        raise ValueError(f"Missing function {signature}")
    return match.start()


logic = host[definition("void SV_OasisEndRound"):definition("void SV_OasisLink")]
notice = host[definition("static int SV_OasisResult"):definition("static void SV_OasisSeats")]
fixture = r"""
#include <assert.h>
#define MAX_SCOREBOARD 16
#define MAX_EDICTS 64
#include "oasis_seat_types.h"
#include "oasis_seat.h"
#include "oasis_ranked.h"
enum {ca_dedicated=2, ss_active=1, DEAD_NO=0, FL_MONSTER=32};
typedef struct {int free; struct { float health,deadflag,flags,team; const char *classname; } v;} edict_t;
typedef struct {int active,spawned,netconnection; oq_seat oasis_seat; edict_t *edict;} client_t;
typedef struct {int edict_size,num_edicts;} vm;
static struct {vm qcvm;int active,loadgame,paused,state;} sv;
static vm *qcvm=&sv.qcvm;
static struct {int state;} cls;
static struct {client_t clients[16];int maxclients;} svs;
static struct {int value;} teamplay,deathmatch,coop;
static edict_t entities[MAX_EDICTS];
#define EDICT_NUM(i) (&entities[i])
#define PR_GetString(x) (x)
#define oq_relay_reset(x) ((void)0)
#define Con_Printf(x) fputs(x,stderr)
static client_t *host_client;
static int notices[16];
static char last[128];
#define SV_ClientPrintf(fmt,text) (notices[host_client-svs.clients]++,strcpy(last,text))
""" + logic + notice + r"""
int main(int argc,char **argv)
{
    cls.state=ca_dedicated;
    sv.active=sv.state=deathmatch.value=1;
    svs.maxclients=3;
    qcvm->edict_size=128;
    qcvm->num_edicts=6;
    for(int i=0;i<3;i++) {
        client_t *p=&svs.clients[i];
        p->active=p->spawned=p->netconnection=1;
        p->edict=&entities[i+1];
        p->edict->v.team=1;
    }
    strcpy(svs.clients[0].oasis_seat.avatar,"77a2154a-9bf2-4cf4-a758-15312018a44e");
    strcpy(svs.clients[1].oasis_seat.avatar,"67a2154a-9bf2-4cf4-a758-15312018a44e");
    entities[4].v.flags=FL_MONSTER;
    entities[4].v.classname="monster_test";
    int p=128,q=256,m=512;
    SV_OasisKilled(p,p);
    SV_OasisKilled(384,p);
    SV_OasisKilled(m+1,p);
    SV_OasisKilled(640,p);
    sv.paused=1;
    SV_OasisKilled(m,p);
    sv.paused=0;
    teamplay.value=1;
    SV_OasisKilled(q,p);
    assert(!oq_ranked.used);
    teamplay.value=0;
    SV_OasisSpawn(q);
    SV_OasisKilled(q,p);
    SV_OasisKilled(q,p);
    SV_OasisKilled(m,p);
    SV_OasisKilled(m,p);
    assert(oq_ranked.used==2);
    SV_OasisSpawn(m);
    SV_OasisKilled(m,p);
    assert(oq_ranked.used==3);
    svs.clients[0].active=0;
    SV_OasisSpawn(m);
    SV_OasisKilled(m,q);
    assert(oq_ranked.used==1 && oq_ranked.count==1);
    SV_OasisEndRound();
    assert(!oq_ranked.used);
    const char *dir=getenv("OASIS_RANKED_ROUNDS");
    int64_t now=oq_now_ms();
    host_client=&svs.clients[2];
    oq_poll_results(dir,now,SV_OasisResult);
    assert(host_client==&svs.clients[2] && notices[0]==0 && notices[1]==2 && !notices[2]);
    assert(strstr(last,"submitted"));
    oq_poll_results(dir,now+2100,SV_OasisResult);
    assert(notices[1]==2);
    if(argc==2 && !strcmp(argv[1],"--worker")) {
        svs.clients[1].spawned=0;
        puts("ready");
        fflush(stdout);
        assert(getchar()=='1');
        oq_poll_results(dir,now+4200,SV_OasisResult);
        assert(oq_results[0].outcome==1 && oq_results[1].outcome==1);
        assert(notices[1]==2);
        svs.clients[1].spawned=1;
        oq_poll_results(dir,now+6300,SV_OasisResult);
        oq_poll_results(dir,now+8400,SV_OasisResult);
        assert(!notices[0] && notices[1]==4 && !notices[2]);
        assert(strstr(last,"saved!") && host_client==&svs.clients[2]);
        return 0;
    }
    // Simulate worker receipts without moving the actual interop inputs.
    for(int i=0;i<2;i++) {
        char path[4096];
        snprintf(path,sizeof path,"%s/%s.round.%s",dir,oq_results[i].match,i?"invalid":"saved");
        FILE *f=fopen(path,"wbx");
        assert(f);
        fclose(f);
        if(!i) {
            svs.clients[0].active=1;
            strcpy(svs.clients[0].oasis_seat.avatar,"17a2154a-9bf2-4cf4-a758-15312018a44e");
        }
        oq_poll_results(dir,now+4200+i*2100,SV_OasisResult);
        assert(strstr(last,i?"rejected":"saved!") && notices[1]==3+i);
        assert(!notices[0] && !notices[2] && host_client==&svs.clients[2]);
        assert(remove(path)==0);
    }
    oq_poll_results(dir,now+100000,SV_OasisResult);
    assert(notices[1]==4);
    oq_result *pending=&oq_results[0];
    memset(pending,0,sizeof(*pending));
    strcpy(pending->match,"old");
    strcpy(pending->avatars[0],svs.clients[0].oasis_seat.avatar);
    strcpy(pending->avatars[1],svs.clients[1].oasis_seat.avatar);
    oq_forget_slot(0);
    oq_poll_results(dir,now+100001,SV_OasisResult);
    assert(!notices[0] && notices[1]==5 && strstr(last,"later"));
    memset(pending,0,sizeof(*pending));
    strcpy(pending->match,"transition");
    pending->outcome=1;
    pending->queued=now;
    strcpy(pending->avatars[0],svs.clients[0].oasis_seat.avatar);
    strcpy(pending->avatars[1],svs.clients[1].oasis_seat.avatar);
    svs.clients[0].spawned=0;
    oq_poll_results(dir,now,SV_OasisResult);
    assert(!notices[0] && notices[1]==6);
    svs.clients[0].spawned=1;
    oq_poll_results(dir,now+2100,SV_OasisResult);
    assert(notices[0]==1 && notices[1]==6 && strstr(last,"saved!"));
    // The map changes before the worker has finished. One player loads late.
    memset(pending,0,sizeof(*pending));
    strcpy(pending->match,"slow-worker");
    pending->queued=now;
    strcpy(pending->avatars[0],svs.clients[0].oasis_seat.avatar);
    strcpy(pending->avatars[1],svs.clients[1].oasis_seat.avatar);
    svs.clients[0].spawned=0;
    oq_poll_results(dir,now,SV_OasisResult);
    assert(notices[0]==1 && notices[1]==7 && strstr(last,"submitted"));
    svs.clients[0].spawned=1;
    oq_poll_results(dir,now+2100,SV_OasisResult);
    assert(notices[0]==2 && notices[1]==7 && strstr(last,"submitted"));
    oq_poll_results(dir,now+4200,SV_OasisResult);
    assert(notices[0]==2 && notices[1]==7);
    pending->outcome=1;
    oq_poll_results(dir,now+6300,SV_OasisResult);
    oq_poll_results(dir,now+8400,SV_OasisResult);
    assert(notices[0]==3 && notices[1]==8 && strstr(last,"saved!"));
    assert(!notices[2] && host_client==&svs.clients[2]);
    // If the worker wins the race, skip the stale notice. A replacement
    // player must never receive either message for the old occupant.
    memset(pending,0,sizeof(*pending));
    strcpy(pending->match,"fast-worker");
    pending->queued=now;
    strcpy(pending->avatars[0],svs.clients[0].oasis_seat.avatar);
    strcpy(pending->avatars[1],svs.clients[1].oasis_seat.avatar);
    svs.clients[0].spawned=svs.clients[1].spawned=0;
    oq_poll_results(dir,now,SV_OasisResult);
    assert(notices[0]==3 && notices[1]==8);
    pending->outcome=2;
    svs.clients[0].spawned=svs.clients[1].spawned=1;
    strcpy(svs.clients[1].oasis_seat.avatar,svs.clients[0].oasis_seat.avatar);
    oq_poll_results(dir,now+2100,SV_OasisResult);
    assert(notices[0]==4 && notices[1]==8 && strstr(last,"rejected"));
    assert(!pending->match[0] && host_client==&svs.clients[2]);
    return 0;
}
"""
with tempfile.TemporaryDirectory() as folder:
    src = Path(folder) / "events.c"
    src.write_text(fixture)
    exe = Path(folder) / "events.exe"
    subprocess.run([*sys.argv[2:], "-std=gnu11", "-I", str(q), str(src), "-o", str(exe)]
                   + (["-lbcrypt"] if os.name == "nt" else []), check=True)
    subprocess.run([str(exe)], env=dict(os.environ, OASIS_RANKED_ROUNDS=folder), check=True)
    if sys.argv[1] == "--native-only":
        print("Native round and receipt checks passed")
        sys.exit(0)
    with tempfile.TemporaryDirectory() as spool:
        with subprocess.Popen([str(exe), "--worker"], env=dict(os.environ, OASIS_RANKED_ROUNDS=spool),
                              stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True) as server:
            try:
                if server.stdout.readline().strip() != "ready":
                    raise RuntimeError("Ranked host failed to queue both rounds")
                subprocess.run(["dotnet", sys.argv[1], spool, "--quake"], check=True, timeout=30)
                server.communicate("1", timeout=10)
                if server.returncode:
                    raise RuntimeError("Ranked host failed to deliver worker receipts")
            finally:
                if server.poll() is None:
                    server.kill()
    print("Both WEB4 receipts reached the linked player after respawn.")
