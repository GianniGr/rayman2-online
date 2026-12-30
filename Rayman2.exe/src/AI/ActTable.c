#include <string.h>

#include "AI.h"
#include "AI/Action.h"
#include "AI/ActTable.h"

/* 0x004827B0 */
void __cdecl fn_vInitActionTableEntry(tdstIntelligence *p_stIntelligence, unsigned char ucNEntry,
                                      unsigned char ucNumRule, tdstNodeInterpret *p_stNode, unsigned char bfUsed);

unsigned char g_ucUseDefaultActionReturn;
unsigned char g_ucNewActionReturn;

/* 0x004826A0 */
unsigned char __cdecl fn_ucIsRuleInActionTable(tdstIntelligence *p_stIntelligence,
                                               unsigned char ucNumRule)
{

	unsigned char ucNbEntries;
	ucNbEntries = M_ActionTableNbEntries(p_stIntelligence);

	if (M_IsActionTableUsed(p_stIntelligence))
	{
		unsigned char ucCurrentEntry;
		struct tdstActionTableEntry_ *p_stEntry;

		p_stEntry = &(M_ActionTableEntryN(p_stIntelligence, 0));
		for (ucCurrentEntry=0;ucCurrentEntry<ucNbEntries;ucCurrentEntry++, p_stEntry++)
		{
			if (p_stEntry->bUsed)
			{
				if (p_stEntry->ucNumRule==ucNumRule)
				{
					return(ucCurrentEntry);
				}
			}
		}
	}
	return (ucNbEntries);
}

/* 0x004826E0 */
unsigned char __cdecl fn_ucIsRuleAndNodeInActionTable(tdstIntelligence *p_stIntelligence,
                                                      unsigned char ucNumRule,
                                                      tdstNodeInterpret *p_stNode)
{

	unsigned char ucNbEntries;

	ucNbEntries = M_ActionTableNbEntries(p_stIntelligence);
	if (M_IsActionTableUsed(p_stIntelligence))
	{
		unsigned char ucCurrentEntry;
		struct tdstActionTableEntry_ *p_stEntry;

		p_stEntry = &(M_ActionTableEntryN(p_stIntelligence, 0));

		for (ucCurrentEntry=0;ucCurrentEntry<ucNbEntries;ucCurrentEntry++, p_stEntry++)
		{

			if (p_stEntry->bUsed)
			{

				if (p_stEntry->ucNumRule==ucNumRule)
				{

					if (p_stEntry->p_stNode ==p_stNode)
					{
						return(ucCurrentEntry);
					}
				}
			}
		}
	}

	return (ucNbEntries);
}

/* 0x00482730 */
unsigned char __cdecl fn_ucFindPlaceInActionTable(tdstIntelligence *p_stIntelligence)
{

	unsigned char ucCurrentEntry;
	unsigned char ucNbEntries;

	ucNbEntries = M_ActionTableNbEntries(p_stIntelligence);

	if (M_ActionTableNbEntriesUsed(p_stIntelligence)<ucNbEntries)
	{
		struct tdstActionTableEntry_ *p_stEntry;

		p_stEntry = &(M_ActionTableEntryN(p_stIntelligence, 0));

		for (ucCurrentEntry=0;ucCurrentEntry<ucNbEntries;ucCurrentEntry++,p_stEntry++)
		{

			if (!p_stEntry->bUsed)
			{
				return(ucCurrentEntry);
			}
		}
	}

	return (ucNbEntries);
}

/* 0x00482760 */
void fn_vUseCurrentActionTableEntry(tdstIntelligence *p_stIntelligence,unsigned char ucNRule,tdstNodeInterpret *p_stNode)
{
    unsigned char ucCurrentEntry=M_ActionTableCurrentEntry(p_stIntelligence);
    if (!M_ActionTableUseFlag(p_stIntelligence,ucCurrentEntry))
    {
        fn_vInitActionTableEntry(p_stIntelligence,ucCurrentEntry,ucNRule,p_stNode,1);
        M_ActionTableNbEntriesUsed(p_stIntelligence)++;
    }
}

/* 0x004827B0 */
void __cdecl fn_vInitActionTableEntry(tdstIntelligence *p_stIntelligence, unsigned char ucNEntry,
                                      unsigned char ucNumRule, tdstNodeInterpret *p_stNode,
                                      unsigned char bfUsed)
{
    M_ActionTableUseActionReturn(p_stIntelligence, ucNEntry) = g_ucUseDefaultActionReturn;
    M_ActionTableNewActionReturn(p_stIntelligence, ucNEntry) = g_ucNewActionReturn;
    M_ActionTableUseFlag(p_stIntelligence, ucNEntry)         = bfUsed;
    M_ActionTableNumNode(p_stIntelligence, ucNEntry)         = p_stNode;
    M_ActionTableNumRule(p_stIntelligence, ucNEntry)         = ucNumRule;
    memset(&(M_ActionTableParam(p_stIntelligence,ucNEntry)),0,sizeof(M_ActionTableParam(p_stIntelligence,ucNEntry)));
}

/* 0x00482820 */
void fn_vUnuseCurrentActionTableEntry(tdstIntelligence *p_stIntelligence)
{

    unsigned char ucCurrentEntry=M_ActionTableCurrentEntry(p_stIntelligence);
    if (M_ActionTableUseFlag(p_stIntelligence,ucCurrentEntry))
    {
        fn_vInitActionTableEntry(p_stIntelligence,ucCurrentEntry,0,NULL,0);
        M_ActionTableNbEntriesUsed(p_stIntelligence)--;
    }
}

/* 0x00482870 */
void __cdecl fn_vUnuseAllRulesWhichHaveGreaterNumRule(struct tdstIntelligence_ *p_stIntelligence,
                                                      unsigned char ucNumRule)
{
    unsigned char ucNbEntries;

    ucNbEntries = M_ActionTableNbEntries(p_stIntelligence);

    if (M_IsActionTableUsed(p_stIntelligence))
    {
        unsigned char					ucCurrentEntry;
        struct tdstActionTableEntry_	*p_stEntry;

        p_stEntry = &(M_ActionTableEntryN(p_stIntelligence, 0));

        for (ucCurrentEntry = 0; ucCurrentEntry < ucNbEntries; ucCurrentEntry++, p_stEntry++)
        {
            if (p_stEntry->bUsed)
            {
                if (p_stEntry->ucNumRule > ucNumRule)
                {
                    fn_vInitActionTableEntry(p_stIntelligence, ucCurrentEntry, 0, NULL, 0);
                    M_ActionTableNbEntriesUsed(p_stIntelligence)--;
                }
            }
        }
    }
}

/* 0x004828E0 */
void __cdecl fn_vUnuseAllRulesFromSchedule(struct tdstIntelligence_ *p_stIntelligence)
{
    unsigned char ucNbEntries;

    if (M_IsActionTableUsed(p_stIntelligence))
    {
        unsigned char            ucCurrentEntry;
        struct tdstActionTableEntry_	*p_stEntry;

        ucNbEntries = M_ActionTableNbEntries(p_stIntelligence);
        p_stEntry = &(M_ActionTableEntryN(p_stIntelligence, 0));

        for (ucCurrentEntry = 0; ucCurrentEntry < ucNbEntries; ucCurrentEntry++, p_stEntry++)
        {
            if (p_stEntry->bUsed)
            {
                if (p_stEntry->ucNumRule == 0)
                {
                    fn_vInitActionTableEntry(p_stIntelligence, ucCurrentEntry, 0, NULL, 0);
                    ucNbEntries--;
                }
            }
        }
        M_ActionTableNbEntriesUsed(p_stIntelligence) = ucNbEntries;
    }
}

/* 0x00482940 */
void fn_vInitActionTable(tdstIntelligence *p_stIntelligence)
{
    unsigned char ucNEntry;
    unsigned char ucNbEntries;

    M_ActionTableNbEntriesUsed(p_stIntelligence) = 0;
    M_ActionTableCurrentEntry(p_stIntelligence) = 0;
    ucNbEntries = M_ActionTableNbEntries(p_stIntelligence);
    for (ucNEntry = 0; ucNEntry < ucNbEntries; ucNEntry++)
    {
        fn_vInitActionTableEntry(p_stIntelligence, ucNEntry, 0, NULL, 0);
    }
}

/* 0x00482990 */
tdstNodeInterpret *__cdecl fn_p_stGetTableAction(tdstIntelligence *p_stIntelligence,
                                                    unsigned char ucNEntry)
{
    g_ucUseDefaultActionReturn = M_ActionTableUseActionReturn(p_stIntelligence, ucNEntry);
    g_ucNewActionReturn        = M_ActionTableNewActionReturn(p_stIntelligence, ucNEntry);
    return M_ActionTableNumNode(p_stIntelligence, ucNEntry);
}
