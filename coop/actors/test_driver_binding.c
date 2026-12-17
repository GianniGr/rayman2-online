#include "oso_driver_binding.h"
#include <assert.h>

static int binding(const char *text,unsigned long generation[4])
{
    const unsigned long owners[4]={1,2,0,4};
    FILE *f=tmpfile();
    int ok;
    assert(f && fputs(text,f)>=0);
    rewind(f);
    ok=oso_driver_binding(f,10,owners,generation);
    fclose(f);
    return ok;
}

int main(void)
{
    unsigned long generation[4]={0};
    assert(binding("10 1 2 0 4 0 2 0 4\n",generation));
    assert(binding("10 1 2 0 4 0 5 0 4\r\n",generation));
    assert(!binding("11 1 2 0 4 1 5 0 4",generation)); /* older presence */
    assert(!binding("10 1 6 0 4 0 6 0 4",generation)); /* replacement */
    assert(!binding("10 1 2 0 4 1 5 0 4",generation)); /* reserved pilot */
    assert(!binding("10 1 2 0 4 0 4 0 6",generation)); /* other owner */
    assert(!binding("10 1 2 0 4 0 6 0 6",generation));
    assert(!binding("10 1 2 0 4 0 7 0 4\n8",generation));
    assert(!binding("10 1 2 0 4 0 4294967296 0 4",generation));
    assert(!binding("10 1 2 0 4 0 8 0",generation));
    assert(!generation[0] && generation[1]==5 && !generation[2] && generation[3]==4);
    return 0;
}
