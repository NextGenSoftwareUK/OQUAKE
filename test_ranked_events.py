"""Pass the built RoundInterop DLL followed by cc (or zig cc on Windows)."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

q = Path(__file__).resolve().parent / "Quake"
host = (q / "host.c").read_text()
logic = host[host.index("void SV_OasisEndRound(void)"):host.index("void SV_OasisLink(void)")]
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
""" + logic + r"""
int main(void)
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
    subprocess.run(["dotnet", sys.argv[1], folder, "--quake"], check=True)
