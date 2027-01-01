/* Standalone test. Always run with a fresh temporary directory. */
#include <assert.h>
#include "Quake/oasis_seat_types.h"
#include "Quake/oasis_seat.h"
int main(int argc,char **argv)
{
    oq_seat seat={0};
    assert(argc==2);
    const char *root=argv[1];
    assert(!oq_seat_issue("relative",&seat,1));
    assert(oq_seat_issue(root,&seat,100));
    assert(!oq_seat_issue(root,&seat,101));
    assert(oq_seat_poll(root,&seat,219)==0);
    assert(oq_seat_poll(root,&seat,220)==-1 && !seat.code[0]);
    assert(oq_seat_issue(root,&seat,300));
    puts(seat.code);
    fflush(stdout);
    if(getchar()!='y') return 2;
    assert(oq_seat_poll(root,&seat,302)==1);
    assert(!strcmp(seat.avatar,"7e01a97d-77b4-40d4-b7ee-ec4319107ad7"));
    assert(seat.progress==3 && !seat.code[0] && !oq_seat_issue(root,&seat,303));
    oq_seat_clear(root,&seat);
    assert(!seat.avatar[0]);
    return 0;
}
