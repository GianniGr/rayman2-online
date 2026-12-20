/* The retail Video page has six parallel arrays: text, position, cursor
 * position and state. Insert a selectable row between Save Resolution and
 * Luminosity. Keep the original setup, resolution preview and brightness
 * slider, including the copies used on redraw and return from a subpage. */
static AI_tdstNodeInterpret *oso_video_setup(AI_tdstNodeInterpret *tree, int confirm)
{
    static const long labels[]={0x17b,0x17d,0x17e,0x17f,0x17c,0x181,0x173};
    enum { columns=6, rows=7, stride=5, rowNodes=columns*stride };
    long size=fn_lTreeLength(tree), start=fn_lFindNode(tree,0,E_ti_TextRef,labels[0])-4;
    long i, j, count, choice=-1, written=0;
    AI_tdstNodeInterpret *copy;
    if (start<0 || start+rows*rowNodes>=size || gs_lNbDsgLine!=2) return NULL;
    for (i=0;i<columns;i++) {
        AI_tdstNodeInterpret *col=tree+start+i*rows*stride;
        for (j=0;j<rows;j++) {
            AI_tdstNodeInterpret *cell=col+j*stride;
            if (!fn_bIsArrayAffect(tree,(long)(cell-tree),size) ||
                M_lDsgVarIdInterpret(cell+2)!=M_lDsgVarIdInterpret(col+2) ||
                cell[3].uParam.lValue!=j) return NULL;
            if (!i) {
                if (cell[4].eType!=E_ti_TextRef || cell[4].uParam.hText!=labels[j]) return NULL;
            } else if (cell[4].eType!=E_ti_Constant) return NULL;
        }
        if (i==3 && (col[4].uParam.lValue!=150 || col[4*stride+4].uParam.lValue!=575)) return NULL;
        if (i==columns-1 && (unsigned long)M_lDsgVarIdInterpret(col+2)!=gs_ulDsgEntryState) return NULL;
    }
    for (count=start+rows*rowNodes;count+8<size;count++)
        if (tree[count].eType==E_ti_Operator && M_eOperatorIdInterpret(tree+count)==C_ulOperatorAffect &&
            tree[count+1].eType==E_ti_DsgVarRef && (unsigned long)M_lDsgVarIdInterpret(tree+count+1)==gs_ulDsgNbLines &&
            tree[count+2].eType==E_ti_Constant && tree[count+2].uParam.lValue==rows) break;
    if (count+8>=size || tree[count+7].eType!=E_ti_DsgVarRef ||
        (unsigned long)M_lDsgVarIdInterpret(tree+count+7)!=gs_ulDsgLastLine ||
        tree[count+8].eType!=E_ti_Constant || tree[count+8].uParam.lValue!=5) return NULL;
    if (confirm) {
        /* Reuse the native "if selected == 4 then" for the same confirm
         * button. The existing frozen wait keeps one press to one toggle. */
        for (i=4;i+6<start;i++)
            if (tree[i].eType==E_ti_KeyWord && M_eKeyWordIdInterpret(tree+i)==eKeyWord_If &&
                tree[i+1].eType==E_ti_Condition && tree[i+2].eType==E_ti_DsgVarRef &&
                (unsigned long)M_lDsgVarIdInterpret(tree+i+2)==gs_ulDsgSelected &&
                tree[i+3].eType==E_ti_Constant && tree[i+3].uParam.lValue==4 &&
                tree[i+4].eType==E_ti_KeyWord && M_eKeyWordIdInterpret(tree+i+4)==eKeyWord_Then &&
                tree[i+5].ucDepth==tree[i+4].ucDepth+1 && tree[i+6].ucDepth==tree[i+5].ucDepth+1)
                choice=i;
        if (choice<0) return NULL;
    }
    copy=fn_p_stNewTree(size+rowNodes+(confirm?7:0));
    if (!copy) return NULL;
    for (i=0;i<size;i++) {
        if (i==choice) {
            AI_tdstNodeInterpret *action=copy+written;
            fn_vCopyNodes(action,tree+i,7,0);
            action[3].uParam.lValue=5;
            action[5].eType=E_ti_Procedure;
            M_eProcedureIdInterpret(action+5)=C_ulProcShellExecute;
            action[6].eType=E_ti_String;
            action[6].uParam.szString="R2:Display";
            written+=7;
        }
        if (i>=start && i<start+rows*rowNodes && (i-start)%(rows*stride)==5*stride) {
            AI_tdstNodeInterpret *row=copy+written;
            unsigned long var=(unsigned long)M_lDsgVarIdInterpret(tree+i+2);
            /* Copy the centered Save Resolution row, then move the two
             * trailing cells up one index, leaving their coordinates alone. */
            fn_vCopyNodes(row,tree+i-stride,3*stride,0);
            row[3].uParam.lValue=5;
            if (row[4].eType==E_ti_TextRef) row[4].uParam.hText=19044;
            else if (var==gs_ulDsgEntryState) row[4].uParam.lValue=C_lStateNormal;
            else if (var==gs_a_ulDsgLine[0] || var==gs_a_ulDsgLine[1]) row[4].uParam.lValue=750;
            row[8].uParam.lValue=6;
            row[13].uParam.lValue=7;
            written+=3*stride;
            i+=2*stride-1;
            continue;
        }
        copy[written]=tree[i];
        if (i==count+2 || i==count+8) copy[written].uParam.lValue++;
        written++;
    }
    /* Navigation follows a column of cursor targets. Keep the whole
     * column aligned, clear of the centered rows on widescreen. */
    start+=confirm?7:0;
    count+=rowNodes+(confirm?7:0);
    for (j=1;j<=6;j++) {
        AI_tdstNodeInterpret *cursor=copy+start+(3*(rows+1)+j)*stride+4;
        cursor->uParam.lValue=32;
        cursor[(rows+1)*stride].uParam.lValue+=80;
    }
    fn_vPatchAffectConstant(copy+start,count-start,gs_ulDsgSelected,5,6);
    return copy;
}

/* Luminosity has its own input behaviour. Its Up branch explicitly
 * selects Save Resolution or the highest supported resolution. The new
 * row is always available, even when Save Resolution is disabled. */
static int oso_video_return(AI_tdstNodeInterpret *slider, AI_tdstComport *video, OsoRuleEdit *edit)
{
    AI_tdstComport *reflex;
    unsigned r;
    long length=fn_lTreeLength(slider);
    if (length<8 || slider[length-4].eType!=E_ti_Procedure ||
        M_eProcedureIdInterpret(slider+length-4)!=71 ||
        slider[length-3].eType!=E_ti_ComportRef || slider[length-2].eType!=E_ti_ComportRef)
        return 0;
    reflex=slider[length-2].uParam.pComport;
    if (!reflex) return 0;
    for (r=0;r<reflex->ucNbRules;r++) {
        AI_tdstTreeInterpret *rule=reflex->p_stRules+r;
        AI_tdstNodeInterpret *t=rule->p_stNodeInterpret, *copy;
        long i, begin, end, size=fn_lTreeLength(t);
        for (i=0;i<size;i++)
            if (t[i].eType==E_ti_ComportRef && t[i].uParam.pComport==video) break;
        if (i==size) continue;
        for (i=0;i+2<size;i++)
            if (t[i].eType==E_ti_Operator && M_eOperatorIdInterpret(t+i)==C_ulOperatorAffect &&
                t[i+1].eType==E_ti_DsgVarRef && (unsigned long)M_lDsgVarIdInterpret(t+i+1)==gs_ulDsgSelected &&
                t[i+2].eType==E_ti_Constant && t[i+2].uParam.lValue==4) break;
        if (i+2>=size || !fn_bFindThenBlock(t,i,&begin,&end) || begin!=i || end!=i+3 ||
            !fn_bFindThenBlock(t,i-1,&begin,&end) || begin!=i-3 || i+4>=size ||
            t[begin].eType!=E_ti_KeyWord || M_eKeyWordIdInterpret(t+begin)!=eKeyWord_If ||
            t[i+3].eType!=E_ti_KeyWord || M_eKeyWordIdInterpret(t+i+3)!=eKeyWord_Else) return 0;
        end=fn_lEndOfArgument(t,i+4,t[begin].ucDepth);
        if (end>=size || t[end].eType!=E_ti_Operator || t[end-1].eType!=E_ti_Constant ||
            t[end-1].uParam.lValue!=1) return 0;
        copy=fn_p_stNewTree(size-(end-begin)+3);
        if (!copy) return 0;
        fn_vCopyNodes(copy,t,begin,0);
        fn_vCopyNodes(copy+begin,t+i,3,-1);
        copy[begin+2].uParam.lValue=5;
        fn_vCopyNodes(copy+begin+3,t+end,size-end,0);
        *edit=(OsoRuleEdit){rule,t,copy};
        return 1;
    }
    return 0;
}

/* Start each model with the original route. Only remove it after a complete
 * Video setup, both return paths and the slider have been identified. */
static void oso_reset_home(void)
{
    oso_page.a_stEntries=oso_entries;
    oso_page.lNbEntries=sizeof oso_entries/sizeof *oso_entries;
}

enum { oso_port_row=6, oso_slider_row=7, oso_title_slot=8 };

/* Keep the same eight actor array cells as the fullscreen patch. The static
 * VIDEO heading uses the native auxiliary text slot (also used by dialogs).
 * A heading is not a cursor target. Use its original localized text handle. */
static void oso_video_heading(AI_tdstNodeInterpret *t, unsigned char depth, int show)
{
    int i;
    memset(t,0,(show?8:4)*sizeof *t);
    for (i=0;i<(show?8:4);i++) {
        t[i].ucDepth=(unsigned char)(depth+(i!=0)+(show && i>=3 && i<=5));
        t[i].eType=E_ti_Constant;
    }
    t[0].eType=E_ti_Procedure;
    M_eProcedureIdInterpret(t)=show?505:506;
    t[1].uParam.lValue=oso_title_slot;
    if (show) {
        t[2].eType=E_ti_Vector;
        t[3].uParam.lValue=500;
        t[4].uParam.lValue=150;
        t[5].uParam.lValue=20;
        t[6].eType=E_ti_TextRef;
        t[6].uParam.hText=0x173;
        t[7].uParam.lValue=255;
    }
}

/* The two native exits from Video and the two exits while adjusting
 * brightness hide the slider. Reuse those same two sprite calls on entry
 * to Port Options and retire the auxiliary heading on all four exits. */
static AI_tdstNodeInterpret *oso_video_exits(AI_tdstComport *page,OsoRuleEdit *edits)
{
    AI_tdstNodeInterpret *hide=NULL;
    unsigned r,found=0;
    if (!page) return NULL;
    for (r=0;r<page->ucNbRules;r++) {
        AI_tdstTreeInterpret *rule=page->p_stRules+r;
        AI_tdstNodeInterpret *t=rule->p_stNodeInterpret,*copy;
        long pos=fn_lFindNode(t,0,E_ti_Procedure,503),size=fn_lTreeLength(t);
        if (pos<0 || pos+24>=size || t[pos+12].eType!=E_ti_Procedure ||
            M_eProcedureIdInterpret(t+pos+12)!=503 || t[pos+1].uParam.lValue!=50 ||
            t[pos+13].uParam.lValue!=120 || t[pos+21].uParam.lValue!=0 ||
            fn_lEndOfArgument(t,pos+13,t[pos].ucDepth)!=pos+24) continue;
        if (found==2 || !(copy=fn_p_stNewTree(size+4))) return NULL;
        hide=t+pos;
        fn_vCopyNodes(copy,t,pos,0);
        oso_video_heading(copy+pos,t[pos].ucDepth,0);
        fn_vCopyNodes(copy+pos+4,t+pos,size-pos,0);
        edits[found++]=(OsoRuleEdit){rule,t,copy};
    }
    return found==2?hide:NULL;
}

/* Insert the choice after the native confirm wait. Use the same control
 * template as the other settings pages, including dynamic enabled states. */
static AI_tdstNodeInterpret *oso_port_layout(AI_tdstNodeInterpret *t,AI_tdstScriptAI *model,
    AI_tdstNodeInterpret *setup,long length,AI_tdstNodeInterpret *hide)
{
    static const long y[]={390,300,390,480,570,660,750,850};
    long start=fn_lFindNode(t,0,E_ti_TextRef,0x17b)-4,size=fn_lTreeLength(t);
    long action=-1,n=0,i,j;
    AI_tdstNodeInterpret *copy,*cells;
    if (start<0 || start+240>=size || t[start+39].uParam.hText!=0x173) return NULL;
    if (hide) {
        for (i=5;i+1<start;i++)
            if (t[i].eType==E_ti_Procedure && M_eProcedureIdInterpret(t+i)==C_ulProcShellExecute &&
                t[i+1].eType==E_ti_String && t[i+1].uParam.szString &&
                !strcmp(t[i+1].uParam.szString,"R2:Display"))
                action=i-5;
        if (action<0 || fn_lFindFrozenWait(t)<4 || fn_lFindFrozenWait(t)>=action) return NULL;
    }
    copy=fn_p_stNewTree(size+8+(hide?5+4+24+length+M_lPageExtraNodes(&gs_stPortOptions):0));
    if (!copy) return NULL;
    if (hide) {
        unsigned char depth=t[action+5].ucDepth;
        fn_vCopyNodes(copy,t,action+5,0);
        copy[action+3].uParam.lValue=oso_port_row;
        n=action+5;
        oso_video_heading(copy+n,depth,0);
        n+=4;
        fn_vCopyNodes(copy+n,hide,24,(int)depth-hide->ucDepth);
        n+=24;
        n+=fn_lCopyPageSetup(&gs_stPortOptions,copy+n,setup,length,depth,model,1);
        n-=action;
        fn_vCopyNodes(copy+action+n,t+action,start-action,0);
    } else fn_vCopyNodes(copy,t,start,0);
    oso_video_heading(copy+start+n,t[start].ucDepth,1);
    n+=8;
    cells=copy+start+n;
    fn_vCopyNodes(cells,t+start,size-start,0);
    for (i=0;i<6;i++) {
        AI_tdstNodeInterpret *column=cells+40*i;
        /* Shift Luminosity to 7, clone Toggle Fullscreen into row 6. */
        fn_vCopyNodes(column+35,column+30,5,0);
        fn_vCopyNodes(column+30,column+25,5,0);
        column[33].uParam.lValue=oso_port_row;
        column[38].uParam.lValue=oso_slider_row;
        if (i==2 || i==4)
            for (j=0;j<8;j++) column[5*j+4].uParam.lValue=y[j]+(i==4 && j?80:0);
    }
    cells[34].uParam.hText=GAM_C_hAdvancedSettingsTitle;
    fn_vPatchAffectConstant(cells,size-start,gs_ulDsgLastLine,6,oso_slider_row);
    fn_vPatchAffectConstant(cells,size-start,gs_ulDsgSelected,6,oso_slider_row);
    return copy;
}

/* Copy Options' actual Video branch. Override its initial cursor after the
 * native resolution checks but before it computes cursor coordinates. */
static AI_tdstNodeInterpret *oso_port_back(AI_tdstNodeInterpret *back,AI_tdstNodeInterpret *options)
{
    long wait=fn_lFindFrozenWait(back),begin,end,k,at,front;
    AI_tdstNodeInterpret *copy;
    k=fn_lFindNode(options,0,E_ti_TextRef,0x181);
    if (wait!=4 || k<0 || !fn_bFindThenBlock(options,k,&begin,&end)) return NULL;
    for (at=k;at+2<end;at++)
        if (options[at].eType==E_ti_Operator && M_eOperatorIdInterpret(options+at)==C_ulOperatorAffect &&
            options[at+1].eType==E_ti_DsgVarRef &&
            (unsigned long)M_lDsgVarIdInterpret(options+at+1)==gs_ulDsgNbLines &&
            options[at+2].eType==E_ti_Constant && options[at+2].uParam.lValue==8) break;
    if (at+2>=end) return NULL;
    front=fn_lEndOfArgument(back,wait+1,back[wait].ucDepth);
    copy=fn_p_stNewTree(front+end-begin+4);
    if (!copy) return NULL;
    fn_vCopyNodes(copy,back,front,0);
    fn_vCopyNodes(copy+front,options+begin,at-begin,(int)back[wait].ucDepth-options[begin].ucDepth);
    front+=at-begin;
    fn_vCopyNodes(copy+front,options+at,3,(int)back[wait].ucDepth-options[at].ucDepth);
    M_lDsgVarIdInterpret(copy+front+1)=gs_ulDsgSelected;
    copy[front+2].uParam.lValue=oso_port_row;
    fn_vCopyNodes(copy+front+3,options+at,end-at,(int)back[wait].ucDepth-options[begin].ucDepth);
    copy[front+3+end-at]=back[fn_lTreeLength(back)-1];
    return copy;
}

static void oso_move_port(AI_tdstScriptAI *model,AI_tdstComport *video,AI_tdstNodeInterpret *options,
    AI_tdstNodeInterpret *setup,long length,OsoRuleEdit *fullscreen,unsigned count)
{
    static tdstPageEntry home[6];
    OsoRuleEdit edits[C_lMaxPatchedTrees+6];
    AI_tdstNodeInterpret *hide,*entry=NULL;
    unsigned i,n=4,backs=0,slider=0,button=0;
    if (oso_page.lNbEntries!=7 || oso_entries[3].p_stSubPage!=&gs_stPortOptions ||
        !(hide=oso_video_exits(video,edits))) return;
    for (i=0;i<count;i++) {
        AI_tdstTreeInterpret *rule=fullscreen[i].rule;
        AI_tdstNodeInterpret *t=fullscreen[i].replacement,*copy;
        long size=fn_lTreeLength(t);
        if (fn_lFindNode(t,0,E_ti_TextRef,0x181)>=0) {
            int confirm=fn_lFindNode(t,0,E_ti_Procedure,C_ulProcShellExecute)>=0;
            button+=confirm;
            copy=oso_port_layout(t,model,setup,length,confirm?hide:NULL);
            if (fullscreen[i].original==options) entry=copy;
        } else {
            /* The slider trigger and the reflex that returns from it. */
            if (size<8) return;
            copy=fn_p_stNewTree(size);
            if (!copy) return;
            fn_vCopyNodes(copy,t,size,0);
            if (t[size-4].eType==E_ti_Procedure && M_eProcedureIdInterpret(t+size-4)==71 &&
                t[size-3].eType==E_ti_ComportRef && t[3].uParam.lValue==6) {
                if (slider++ || !oso_video_exits(t[size-3].uParam.pComport,edits+2)) return;
                copy[3].uParam.lValue=oso_slider_row;
            } else fn_vPatchAffectConstant(copy,size,gs_ulDsgSelected,5,oso_port_row);
        }
        if (!copy) return;
        edits[n++]=(OsoRuleEdit){rule,t,copy};
    }
    if (!entry || slider!=1 || button!=1) return;
    for (i=0;i<gs_stPortOptions.stComport.ucNbRules;i++) {
        AI_tdstTreeInterpret *rule=gs_stPortOptions.a_stRules+i;
        AI_tdstNodeInterpret *t=rule->p_stNodeInterpret,*copy;
        if (fn_lFindNode(t,0,E_ti_TextRef,OSO_TITLE)<0) continue;
        if (backs==2 || !(copy=oso_port_back(t,entry))) return;
        edits[n++]=(OsoRuleEdit){rule,t,copy};
        backs++;
    }
    if (backs!=2 || oso_edit_count+n>sizeof oso_edits/sizeof *oso_edits) return;
    for (i=0;i<n;i++) {
        oso_edits[oso_edit_count++]=edits[i];
        edits[i].rule->p_stNodeInterpret=edits[i].replacement;
    }
    /* Both original Port Back rules registered a seven-row copy of
     * Multiplayer. They were just replaced with Video rules. Drop their
     * state writers before shrinking the page; Host and Join are built next. */
    {
        long from,to=0;
        for (from=0;from<gs_lNbStateNodes;from++) {
            if (gs_a_p_stStatePage[from]==&oso_page) continue;
            gs_a_p_stStatePage[to]=gs_a_p_stStatePage[from];
            gs_a_p_stStateNode[to]=gs_a_p_stStateNode[from];
            gs_a_lStateEntry[to++]=gs_a_lStateEntry[from];
        }
        gs_lNbStateNodes=to;
    }
    memcpy(home,oso_entries,3*sizeof *home);
    memcpy(home+3,oso_entries+4,3*sizeof *home);
    oso_page.a_stEntries=home;
    oso_page.lNbEntries=6;
}

static void oso_patch_video(AI_tdstScriptAI *model, AI_tdstNodeInterpret *options,
                            AI_tdstNodeInterpret *setup,long lengthSetup)
{
    AI_tdstComport *first=(AI_tdstComport *)model->p_stComport, *video=NULL;
    OsoRuleEdit pending[C_lMaxPatchedTrees];
    unsigned long c;
    unsigned n=0, confirm=0, slider=0, r;
    long i=fn_lFindNode(options,0,E_ti_TextRef,0x181), begin, end;
    if (!gs_bDsgLastLine || i<0 || !fn_bFindThenBlock(options,i,&begin,&end)) return;
    for (i=begin;i<end;i++)
        if (options[i].eType==E_ti_ComportRef)
            for (c=0;c<model->ulNbComport;c++)
                if (options[i].uParam.pComport==first+c) video=first+c;
    if (!video) return;
    for (c=0;c<model->ulNbComport;c++) for (r=0;r<first[c].ucNbRules;r++) {
        AI_tdstTreeInterpret *rule=first[c].p_stRules+r;
        AI_tdstNodeInterpret *t=rule->p_stNodeInterpret, *replacement;
        if (fn_lFindNode(t,0,E_ti_TextRef,0x181)>=0) {
            int button=first+c==video && t[0].eType==E_ti_KeyWord && M_eKeyWordIdInterpret(t)==eKeyWord_If;
            replacement=oso_video_setup(t,button);
            confirm+=button;
        } else if (first+c==video && fn_lTreeLength(t)>5 &&
                   t[0].eType==E_ti_KeyWord && M_eKeyWordIdInterpret(t)==eKeyWord_If &&
                   t[1].eType==E_ti_Condition && t[2].eType==E_ti_DsgVarRef &&
                   (unsigned long)M_lDsgVarIdInterpret(t+2)==gs_ulDsgSelected &&
                   t[3].eType==E_ti_Constant && t[3].uParam.lValue==5) {
            long length=fn_lTreeLength(t);
            if (n>=C_lMaxPatchedTrees || !oso_video_return(t,video,&pending[n])) return;
            n++;
            replacement=fn_p_stNewTree(length);
            if (!replacement) return;
            fn_vCopyNodes(replacement,t,length,0);
            replacement[3].uParam.lValue=6;
            slider++;
        } else continue;
        if (!replacement || n>=C_lMaxPatchedTrees) return;
        pending[n++]=(OsoRuleEdit){rule,t,replacement};
    }
    /* Commit together so unsupported menu models keep their stock layout. */
    if (confirm!=1 || slider!=1 || n<4 || oso_edit_count+n>sizeof(oso_edits)/sizeof(*oso_edits)) return;
    for (r=0;r<n;r++) {
        oso_edits[oso_edit_count++]=pending[r];
        pending[r].rule->p_stNodeInterpret=pending[r].replacement;
    }
    oso_move_port(model,video,options,setup,lengthSetup,pending,n);
}
