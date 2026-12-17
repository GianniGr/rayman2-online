/* Included by AI/Intell.c. Build names from the exact selected engine enums,
   including its platform-specific omissions. Never re-evaluate an AI node. */
extern long oso_ai_watch;
extern void oso_ai_observe(void *, unsigned, const char *, int);

static const char *const oso_conditions[eNbCond] = {
#define M_DEFINE_CONDITION(a,b,c,d,e,f,g) #a,
#include "AI/DefCond.h"
};
static const char *const oso_functions[eNbFunc] = {
#define M_DEFINE_FUNCTION(a,b,c,d,e,f,g,h) #a,
#include "AI/DefFunc.h"
};
static const char *const oso_procedures[eNbProcedure] = {
#define M_DEFINE_PROCEDURE(a,b,c,d,e,f,g) #a,
#include "AI/DefProc.h"
};
static const char *const oso_actions[eNbMetaAction] = {
#define M_DEFINE_METAACTION(a,b,c,d,e,f,g) #a,
#include "AI/DefAct.h"
};

#define OSO_OBSERVE(table,id,result) do { \
    if (oso_ai_watch && (unsigned)(id) < sizeof(table)/sizeof((table)[0])) \
        oso_ai_observe(p_SuperObjPerso,g_ucNRule,(table)[id],result); \
} while (0)
