"""Exercise the actual Windows input queue with synthetic clipboard text only."""
from pathlib import Path
import tempfile
import subprocess
import os

root=Path(__file__).resolve().parents[1]
src=(root/"menu/oso_menu.h").read_text()
validator=src[src.index("int oso_valid_ip("):src.index("static void oso_commit_name(")]
fixture=r'''
#include <windows.h>
#include <assert.h>
#include <wchar.h>
static const WCHAR *clip;
static int opened, closed;
#undef OpenClipboard
#define OpenClipboard(x) (++opened)
#define GetClipboardData(x) ((HANDLE)clip)
#define GlobalLock(x) (x)
#define GlobalSize(x) ((wcslen((WCHAR *)(x))+1)*sizeof(WCHAR))
#define GlobalUnlock(x) ((void)0)
#define CloseClipboard() (++closed)
#include "oso_text_input.h"

static void check(int row,const WCHAR *s,const char *expected)
{
    oso_text_select(row);
    clip=s;
    oso_text_message(WM_CHAR,22);
    if(expected){
        assert(oso_text_take()==127);
        while(*expected) assert(oso_text_take()==*expected++);
    }
    assert(!oso_text_take());
}
int main(void)
{
    int i;
    check(0,L"345",NULL);
    assert(opened==0);
    check(1,L" 26.10.255.9\r\n","26.10.255.9");
    check(1,L"255.255.255.255","255.255.255.255");
    check(1,L"127.0.0.1:28772",NULL);
    check(1,L"28772",NULL);
    check(1,L"1.2.3.256",NULL);
    check(1,L"0.0.0.0",NULL);
    check(2,L"127.0.0.1",NULL);
    check(2,L"65536",NULL);
    check(2,L"0",NULL);
    check(2,L"65535","65535");
    check(2,L" 28772 \n","28772");
    check(2,L"28772x",NULL);
    check(2,NULL,NULL);
    clip=L"123";
    oso_text_message(WM_CHAR,22);
    oso_text_select(1);
    assert(!oso_text_take());
    for (i=0;i<60;i++) oso_text_message(WM_CHAR,'3');
    clip=L"127.0.0.1";
    oso_text_message(WM_CHAR,22);
    for (i=0;i<60;i++) assert(oso_text_take()=='3');
    assert(!oso_text_take());
    for(i=0;i<100;i++) check(1,L"127.0.0.1","127.0.0.1");
    assert(opened==closed);
    return 0;
}
'''
if __name__=="__main__":
    with tempfile.TemporaryDirectory() as temp:
        (Path(temp)/"paste.c").write_text(fixture+validator,encoding="ascii")
        vs=Path(os.environ["ProgramFiles"])/"Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars32.bat"
        subprocess.run('call "'+str(vs)+'" >nul && cl /nologo /std:c11 /I"'+str(root/"menu")+'" paste.c && paste.exe',
                       shell=True,cwd=temp,check=True)
        print("PASS separate Ctrl+V fields, validation, focus, queue capacity and wrapping")

