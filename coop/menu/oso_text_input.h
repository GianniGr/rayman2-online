/* One producer (the game's own window) and one consumer (the engine).
 * Never edit gameplay buffers from the window thread. Changing focus
 * invalidates queued characters, including those from an earlier visit. */
#ifndef OSO_TEXT_INPUT_H
#define OSO_TEXT_INPUT_H

#define OSO_TEXT_CAP 64
static volatile LONG oso_text_focus, oso_text_read, oso_text_write;
static struct { LONG focus; char ch; } oso_text_chars[OSO_TEXT_CAP];

void oso_text_select(int row)
{
    LONG current = InterlockedCompareExchange(&oso_text_focus,0,0);
    if ((current & 3) != row) {
        LONG tag = ((current & 0x3ffffffc) + 4) | row;
        InterlockedExchange(&oso_text_focus,tag);
    }
}

extern int oso_valid_ip(const char *s);

static int oso_paste_space(WCHAR c)
{
    return c==' ' || c=='\r' || c=='\n' || c=='\t';
}

/* Read only on request. The clipboard is never written or logged. */
static int oso_clip_field(int row, char *out)
{
    HANDLE data;
    const WCHAR *text;
    SIZE_T count, pos=0;
    int n=0, port=0, valid=0;
    if (!OpenClipboard(NULL)) return 0;
    data=GetClipboardData(CF_UNICODETEXT);
    text=data ? (const WCHAR *)GlobalLock(data) : NULL;
    if (text) {
        count=GlobalSize(data)/sizeof(WCHAR);
        if (count>128) count=128;
        while (pos<count && oso_paste_space(text[pos])) ++pos;
        while (pos<count && n<(row==1 ? 15 : 5)) {
            WCHAR c=text[pos];
            if (c>='0' && c<='9') {
                if (row==2) port=port*10+(c-'0');
            } else if (row!=1 || c!='.') break;
            out[n++]=(char)c;
            ++pos;
        }
        out[n]=0;
        while (pos<count && oso_paste_space(text[pos])) ++pos;
        valid=pos<count && !text[pos] && (row==1 ? oso_valid_ip(out) : port>0 && port<=65535);
        GlobalUnlock(data);
    }
    CloseClipboard();
    return valid ? n : 0;
}

static void oso_text_message(UINT message, WPARAM value)
{
    LONG focus, at, read;
    char keys[17];
    int i, n=1;
    focus=InterlockedCompareExchange(&oso_text_focus,0,0);
    if (!(focus & 3)) return;
    if ((message==WM_CHAR && value==22) || message==WM_PASTE) {
        /* TranslateMessage emits SYN for Ctrl+V. Publish the entire
           replacement at once so a full queue cannot erase a field. */
        keys[0]=127;
        n=oso_clip_field(focus & 3,keys+1);
        if (!n) return;
        ++n;
    } else if (message==WM_CHAR) {
        if (value==',' || value=='.') keys[0]='.';
        else if (value=='\b' || (value>='0' && value<='9')) keys[0]=(char)value;
        else return;
    } else if (message==WM_KEYDOWN && value==VK_DELETE) keys[0]=127;
    else return;
    at=InterlockedCompareExchange(&oso_text_write,0,0);
    read=InterlockedCompareExchange(&oso_text_read,0,0);
    if ((read+OSO_TEXT_CAP-at-1)%OSO_TEXT_CAP<n) return;
    for (i=0;i<n;++i) {
        oso_text_chars[at].focus=focus;
        oso_text_chars[at].ch=keys[i];
        at=(at+1)%OSO_TEXT_CAP;
    }
    InterlockedExchange(&oso_text_write,at);
}

int oso_text_take(void)
{
    LONG at=InterlockedCompareExchange(&oso_text_read,0,0);
    LONG end=InterlockedCompareExchange(&oso_text_write,0,0);
    LONG focus=InterlockedCompareExchange(&oso_text_focus,0,0);
    while (at!=end) {
        int ch=oso_text_chars[at].focus==focus ? oso_text_chars[at].ch : 0;
        at=(at+1)%OSO_TEXT_CAP;
        InterlockedExchange(&oso_text_read,at);
        if (ch) return ch;
    }
    return 0;
}
#endif
