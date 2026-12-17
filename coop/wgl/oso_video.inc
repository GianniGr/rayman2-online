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

static void oso_patch_video(AI_tdstScriptAI *model, AI_tdstNodeInterpret *options)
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
}
