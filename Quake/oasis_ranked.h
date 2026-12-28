/* Dedicated server only. No console command or client-provided score enters this path. */
#ifndef OASIS_RANKED_H
#define OASIS_RANKED_H
#include "ranked_host.h"
#ifndef _WIN32
#include <sys/time.h>
#endif

#define OQ_MAX_DEATHS 8192
typedef struct {
    char match[37], players[MAX_SCOREBOARD][37];
    ow_seat seats[MAX_SCOREBOARD];
    int map[MAX_SCOREBOARD], count, closed;
    int64_t start,end;
    char lives[OQ_MAX_DEATHS][37], species[OQ_MAX_DEATHS][129];
    ow_death deaths[OQ_MAX_DEATHS];
    size_t used;
} oq_ranked_round;
static oq_ranked_round oq_ranked;
static unsigned char oq_scored[MAX_EDICTS];

static int64_t oq_now_ms(void)
{
#ifdef _WIN32
    FILETIME ft;
    ULARGE_INTEGER ticks;
    GetSystemTimeAsFileTime(&ft);
    ticks.LowPart=ft.dwLowDateTime;
    ticks.HighPart=ft.dwHighDateTime;
    return (int64_t)(ticks.QuadPart/10000)-11644473600000LL;
#else
    struct timeval tv;
    if(gettimeofday(&tv,NULL)) return 0;
    return (int64_t)tv.tv_sec*1000+tv.tv_usec/1000;
#endif
}

static int oq_id(char id[37])
{
    unsigned char bytes[16];
    const char *hex="0123456789abcdef";
    if(!oq_random_bytes(bytes,16)) return 0;
    bytes[6]=(bytes[6]&15)|64;
    bytes[8]=(bytes[8]&63)|128;
    int j=0;
    for(int i=0;i<16;i++) {
        if(i==4 || i==6 || i==8 || i==10) id[j++]='-';
        id[j++]=hex[bytes[i]>>4];
        id[j++]=hex[bytes[i]&15];
    }
    id[j]=0;
    return 1;
}

/* Keep only notification state here. The worker owns every published round. */
typedef struct {
    char match[37], avatars[MAX_SCOREBOARD][37];
    int64_t queued, next;
    unsigned char announced[MAX_SCOREBOARD];
    int outcome;
} oq_result;
#define OQ_RESULT_SLOTS 16
static oq_result oq_results[OQ_RESULT_SLOTS];
static unsigned oq_next_result;

static void oq_watch_round(const oq_ranked_round *r,int64_t now)
{
    oq_result *result=&oq_results[oq_next_result++ % OQ_RESULT_SLOTS];
    memset(result,0,sizeof(*result));
    strcpy(result->match,r->match);
    result->queued=now;
    for(int i=0;i<MAX_SCOREBOARD;i++)
        if(r->map[i]>=0 && r->map[i]<r->count)
            strcpy(result->avatars[i],r->players[r->map[i]]);
}

static void oq_forget_slot(int slot)
{
    if(slot<0 || slot>=MAX_SCOREBOARD) return;
    for(int i=0;i<OQ_RESULT_SLOTS;i++) oq_results[i].avatars[slot][0]=0;
}

static void oq_poll_results(const char *dir,int64_t now,
    int (*notify)(int,const char *,const char *))
{
    if(!dir || !*dir || now<=0) return;
    for(int i=0;i<OQ_RESULT_SLOTS;i++) {
        oq_result *result=&oq_results[i];
        if(!result->match[0] || (now>=result->queued && now<result->next)) continue;
        result->next=now+2000;
        const char *message=NULL;
        int done=result->outcome;
        for(int bad=0;!done && bad<2;bad++) {
            char path[4096];
            int n=snprintf(path,sizeof path,"%s/%s.round.%s",dir,result->match,bad?"invalid":"saved");
            if(n<0 || (size_t)n>=sizeof path) break;
            FILE *f=fopen(path,"rb");
            if(!f) continue;
            fclose(f);
            done=result->outcome=bad+1;
            break;
        }
        if(done) message=done==2?"Ranked round rejected. Ask the host for help.":"Round saved! Check Sprints for results.";
        if(!done && (now<result->queued || now-result->queued>=90000)) {
            message="Results pending. Check Sprints later.";
            done=1;
        }
        if(!message) message="Ranked round submitted. Waiting for results.";
        int waiting=0;
        for(int slot=0;slot<MAX_SCOREBOARD;slot++) {
            // Each player finishes loading independently. A receipt supersedes
            // an undelivered submission notice and must still reach every seat.
            if(!result->avatars[slot][0] || (!done && result->announced[slot])) continue;
            if(!notify(slot,result->avatars[slot],message)) waiting=1;
            else if(done) result->avatars[slot][0]=0;
            else result->announced[slot]=1;
        }
        if(done && (!waiting || now<result->queued || now-result->queued>=90000)) result->match[0]=0;
    }
}

static int oq_close_round(const char *dir,int64_t now)
{
    oq_ranked_round *r=&oq_ranked;
    if(!r->used) { r->count=0; return 1; }
    if(!r->closed) {
        r->closed=1;
        int64_t last=r->deaths[r->used-1].at;
        r->end=now>last ? now : last+1;
    }
    ow_round round={OW_OQUAKE,r->match,1,0,r->start,r->end,r->seats,(size_t)r->count,r->deaths,r->used};
    if(!ow_queue_round(dir,&round)) return 0;
    oq_watch_round(r,now);
    r->used=0;
    r->count=r->closed=0;
    return 1;
}

/* Slots are frozen for the lifetime of this scoreboard. A new linked player,
   disconnect or team change ends the old scoreboard before another credit. */
static int oq_roster(const char *dir,int64_t now,int slots,const char **players,const int *teams)
{
    oq_ranked_round *r=&oq_ranked;
    if(slots<1 || slots>MAX_SCOREBOARD || now<=0) return 0;
    int changed=r->closed || r->used==OQ_MAX_DEATHS;
    int count=0;
    for(int i=0;i<slots;i++) {
        if(!players[i]) continue;
        if(!ow_uuid(players[i]) || teams[i]<0) return 0;
        for(int k=0;k<i;k++) if(players[k] && !strcmp(players[k],players[i])) return 0;
        if(count>=r->count || r->map[i]!=count || strcmp(r->players[count],players[i]) ||
            r->seats[count].team!=teams[i]) changed=1;
        count++;
    }
    if(!count) return 0;
    if(r->count==count && !changed) return 1;
    if(!oq_close_round(dir,now) || !oq_id(r->match)) return 0;
    r->start=now;
    for(int i=0;i<MAX_SCOREBOARD;i++) r->map[i]=-1;
    for(int i=0;i<slots;i++) {
        if(!players[i]) continue;
        int index=r->count++;
        r->map[i]=index;
        memcpy(r->players[index],players[i],37);
        r->seats[index].avatar=r->players[index];
        r->seats[index].clan="00000000-0000-0000-0000-000000000000";
        r->seats[index].team=teams[i];
    }
    return 1;
}

static int oq_record_death(int killer,int victim,const char *monster,int64_t now)
{
    oq_ranked_round *r=&oq_ranked;
    if(r->closed || r->used>=OQ_MAX_DEATHS || now<r->start ||
        (r->used && now<r->deaths[r->used-1].at) || killer<0 || killer>=r->count ||
        victim< -1 || victim>=r->count || killer==victim) return 0;
    if(victim>=0 && (monster || (r->seats[killer].team && r->seats[killer].team==r->seats[victim].team))) return 0;
    size_t n=r->used;
    if(victim<0) {
        if(!monster || !*monster || strlen(monster)>128 ||
            strspn(monster,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-. :")!=strlen(monster)) return 0;
        strcpy(r->species[n],monster);
        monster=r->species[n];
    }
    if(!oq_id(r->lives[n])) return 0;
    ow_death death={r->lives[n],killer,victim,monster,now};
    r->deaths[n]=death;
    r->used++;
    return 1;
}
#endif
