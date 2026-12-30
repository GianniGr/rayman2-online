/*
 =======================================================================================
  Name        : WideIpt.c
  Description : fix data for targets with wide pointers: the input actions (entry elements and
                their key word elements), built from the 32-bit images (RAYMAN2_WIDE_LEVELS,
                docs/PLAN.md "64-bit data"; the original engine's console loader:
                IPT/Specif/U_IPTScr.c, IPT_fn_vLoadAllKeyActions)

  The console loader allocates the input structure's array of entry elements and fills each
  one, its key word elements from the binary script (an entry parameter through
  fn_pvGetLoaded: the entries are loaded before). The PC's fix image holds the array and the
  key word arrays themselves: every element is created first (a key word element may name any
  entry), then filled field by field. A key word element's union holds an entry (a pointer
  slot) or a value; the block's table names which.
  The key and pad name table (IPT_gd_hKeyAndPadDefine, a fix .gpt root; no console loader: the
  consoles leave it out) is copied record by record up to its 0xFFFF key, the end record kept.
  A name is a string where the block's table names a slot; the other names are addresses in the
  retail exe's .bss that no retail code names (docs/PLAN.md, open question): kept as the value,
  as the engine keeps them.
 =======================================================================================
 */

#include <string.h>

#include "IPT/IPT.h"
#include "GAM/Specif/WideLoad.h"

/* IPT_tdstEntryElement, retail layout (0x18 bytes, the stride of the input structure's array) */
#define C_ulEntryNbKeyWords             0x00
#define C_ulEntryKeyWordArray           0x04
#define C_ulEntryName                   0x08
#define C_ulEntryState                  0x0C
#define C_ulEntryAnalogicValue          0x10
#define C_ulEntryIsActivate             0x14
#define C_ulEntrySaveInOptions          0x15
#define C_ulSizeofEntry                 0x18

/* IPT_tdstKeyWordElement, retail layout (0x08 bytes) */
#define C_ulKeyWordUnion                0x00
#define C_ulKeyWordResult               0x04
#define C_ulKeyWordMinCounter           0x05
#define C_ulKeyWordMaxCounter           0x06
#define C_ulSizeofKeyWord               0x08

/* IPT_tdstKeyAndPadDefine, retail layout (0x0C bytes) */
#define C_ulKeyAndPadBasedKey           0x00
#define C_ulKeyAndPadFrenchKey          0x04
#define C_ulKeyAndPadAmericanKey        0x08
#define C_ulSizeofKeyAndPad             0x0C
#define C_uwKeyAndPadEnd                0xFFFF

static void fn_vFillEntryElement(IPT_tdstEntryElement *_hEntryElement, SNA_tdxWideAddress _xEntry);

/* an entry the array does not hold (none expected): built alone */
IPT_tdstEntryElement *IPT_fn_hWideLoadEntryElement(SNA_tdxWideAddress _xEntry)
{
    IPT_tdstEntryElement *hEntryElement;

    if (_xEntry == 0)
        return NULL;
    hEntryElement = (IPT_tdstEntryElement *)SNA_fn_p_vWideFind(_xEntry, eWideKindEntryElement);
    if (hEntryElement != NULL)
        return hEntryElement;
    hEntryElement = (IPT_tdstEntryElement *)SNA_fn_p_vWideAlloc(_xEntry, sizeof(IPT_tdstEntryElement));
    if (hEntryElement == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xEntry, eWideKindEntryElement, hEntryElement);
    fn_vFillEntryElement(hEntryElement, _xEntry);
    return hEntryElement;
}

/* the key word elements: an entry where the table names a slot, else the value */
static IPT_tdstKeyWordElement *fn_d_stLoadKeyWords(SNA_tdxWideAddress _xArray, unsigned long _ulNbKeyWords)
{
    IPT_tdstKeyWordElement *d_stKeyWord;
    SNA_tdxWideAddress xKeyWord;
    unsigned long ulKeyWord;

    if (_xArray == 0)
        return NULL;
    d_stKeyWord = (IPT_tdstKeyWordElement *)SNA_fn_p_vWideFind(_xArray, eWideKindKeyWordElements);
    if (d_stKeyWord != NULL)
        return d_stKeyWord;
    d_stKeyWord = (IPT_tdstKeyWordElement *)SNA_fn_p_vWideAlloc(_xArray, _ulNbKeyWords * sizeof(IPT_tdstKeyWordElement));
    if (d_stKeyWord == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xArray, eWideKindKeyWordElements, d_stKeyWord);
    for (ulKeyWord = 0; ulKeyWord < _ulNbKeyWords; ulKeyWord++)
    {
        xKeyWord = _xArray + C_ulSizeofKeyWord * ulKeyWord;
        if (SNA_fn_bWideIsSlot(xKeyWord + C_ulKeyWordUnion))
            d_stKeyWord[ulKeyWord].u_ElementUnion.hEntryElement =
                IPT_fn_hWideLoadEntryElement(SNA_fn_xWideReadPointer(xKeyWord + C_ulKeyWordUnion));
        else
            d_stKeyWord[ulKeyWord].u_ElementUnion.ulNumberOfSequence = SNA_fn_ulWideReadDword(xKeyWord + C_ulKeyWordUnion);
        d_stKeyWord[ulKeyWord].ucResult = SNA_fn_ucWideReadByte(xKeyWord + C_ulKeyWordResult);
        d_stKeyWord[ulKeyWord].ucMinCounterInput = SNA_fn_ucWideReadByte(xKeyWord + C_ulKeyWordMinCounter);
        d_stKeyWord[ulKeyWord].ucMaxCounterInput = SNA_fn_ucWideReadByte(xKeyWord + C_ulKeyWordMaxCounter);
    }
    return d_stKeyWord;
}

static void fn_vFillEntryElement(IPT_tdstEntryElement *_hEntryElement, SNA_tdxWideAddress _xEntry)
{
    _hEntryElement->ulNumberOfKeyWordElement = SNA_fn_ulWideReadDword(_xEntry + C_ulEntryNbKeyWords);
    _hEntryElement->d_stKeyWordElementArray = fn_d_stLoadKeyWords(SNA_fn_xWideReadPointer(_xEntry + C_ulEntryKeyWordArray),
                                                                  _hEntryElement->ulNumberOfKeyWordElement);
    _hEntryElement->p_szEntryName = GAM_fn_szWideLoadString(SNA_fn_xWideReadPointer(_xEntry + C_ulEntryName));
    _hEntryElement->lState = SNA_fn_lWideReadLong(_xEntry + C_ulEntryState);
    _hEntryElement->xAnalogicValue = SNA_fn_fWideReadFloat(_xEntry + C_ulEntryAnalogicValue);
    _hEntryElement->bIsActivate = SNA_fn_ucWideReadByte(_xEntry + C_ulEntryIsActivate);
    _hEntryElement->pc_bSaveInOptions = SNA_fn_ucWideReadByte(_xEntry + C_ulEntrySaveInOptions);
}

void IPT_fn_vLoadAllKeyActions(SNA_tdxWideAddress _xEntryElementArray, unsigned long _ulNbEntries)
{
    IPT_tdstEntryElement *d_stEntryElement;
    unsigned long ulEntry;

    if (_xEntryElementArray == 0 || _ulNbEntries == 0
        || SNA_fn_p_vWideFind(_xEntryElementArray, eWideKindEntryElement) != NULL)
        return;
    d_stEntryElement = (IPT_tdstEntryElement *)SNA_fn_p_vWideAlloc(_xEntryElementArray,
                                                                  _ulNbEntries * sizeof(IPT_tdstEntryElement));
    if (d_stEntryElement == NULL)
        return;
    for (ulEntry = 0; ulEntry < _ulNbEntries; ulEntry++)
        SNA_fn_bWideRemember(_xEntryElementArray + C_ulSizeofEntry * ulEntry, eWideKindEntryElement,
                             &d_stEntryElement[ulEntry]);
    for (ulEntry = 0; ulEntry < _ulNbEntries; ulEntry++)
        fn_vFillEntryElement(&d_stEntryElement[ulEntry], _xEntryElementArray + C_ulSizeofEntry * ulEntry);
}

/* a key name: the string where the field is a slot, else the value */
static char *fn_szLoadKeyName(SNA_tdxWideAddress _xField)
{
    if (SNA_fn_bWideIsSlot(_xField))
        return GAM_fn_szWideLoadString(SNA_fn_xWideReadPointer(_xField));
    return (char *)(size_t)SNA_fn_ulWideReadDword(_xField);
}

/* the key and pad name table, its end record (key 0xFFFF) included */
IPT_tdstKeyAndPadDefine *IPT_fn_hWideLoadKeyAndPadDefine(SNA_tdxWideAddress _xTable)
{
    IPT_tdstKeyAndPadDefine *d_stDefine;
    SNA_tdxWideAddress xDefine;
    unsigned long ulNbDefines;
    unsigned long ulDefine;

    if (_xTable == 0)
        return NULL;
    d_stDefine = (IPT_tdstKeyAndPadDefine *)SNA_fn_p_vWideFind(_xTable, eWideKindKeyAndPadDefine);
    if (d_stDefine != NULL)
        return d_stDefine;
    for (ulNbDefines = 1;
         SNA_fn_uwWideReadWord(_xTable + C_ulSizeofKeyAndPad * (ulNbDefines - 1) + C_ulKeyAndPadBasedKey) != C_uwKeyAndPadEnd;
         ulNbDefines++)
        ;
    d_stDefine = (IPT_tdstKeyAndPadDefine *)SNA_fn_p_vWideAlloc(_xTable, ulNbDefines * sizeof(IPT_tdstKeyAndPadDefine));
    if (d_stDefine == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xTable, eWideKindKeyAndPadDefine, d_stDefine);
    for (ulDefine = 0; ulDefine < ulNbDefines; ulDefine++)
    {
        xDefine = _xTable + C_ulSizeofKeyAndPad * ulDefine;
        d_stDefine[ulDefine].uwBasedKey = SNA_fn_uwWideReadWord(xDefine + C_ulKeyAndPadBasedKey);
        d_stDefine[ulDefine].p_szFrenchKey = fn_szLoadKeyName(xDefine + C_ulKeyAndPadFrenchKey);
        d_stDefine[ulDefine].p_szAmericanKey = fn_szLoadKeyName(xDefine + C_ulKeyAndPadAmericanKey);
    }
    return d_stDefine;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void IPT_fn_vWideCheckEntryElement(void *_p_vNative, void *_p_vEngine)
{
    IPT_tdstEntryElement *p_stN = (IPT_tdstEntryElement *)_p_vNative;
    IPT_tdstEntryElement *p_stE = (IPT_tdstEntryElement *)_p_vEngine;
    IPT_tdstKeyWordElement *p_stKeyN;
    IPT_tdstKeyWordElement *p_stKeyE;
    unsigned long ulKeyWord;

    GAM_M_vWideCheckValue(p_stN, p_stE, ulNumberOfKeyWordElement);
    GAM_M_vWideCheckPointer(p_stN, p_stE, d_stKeyWordElementArray, eWideKindKeyWordElements);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_szEntryName, eWideKindString);
    GAM_M_vWideCheckValue(p_stN, p_stE, lState);
    GAM_M_vWideCheckValue(p_stN, p_stE, xAnalogicValue);
    GAM_M_vWideCheckValue(p_stN, p_stE, bIsActivate);
    GAM_M_vWideCheckValue(p_stN, p_stE, pc_bSaveInOptions);
    if (p_stN->d_stKeyWordElementArray == NULL || p_stE->d_stKeyWordElementArray == NULL
        || p_stN->ulNumberOfKeyWordElement != p_stE->ulNumberOfKeyWordElement)
        return;
    for (ulKeyWord = 0; ulKeyWord < p_stE->ulNumberOfKeyWordElement; ulKeyWord++)
    {
        p_stKeyN = &p_stN->d_stKeyWordElementArray[ulKeyWord];
        p_stKeyE = &p_stE->d_stKeyWordElementArray[ulKeyWord];
        if (SNA_fn_bWideIsSlot(SNA_fn_xWideSource(&p_stKeyE->u_ElementUnion)))
            GAM_M_vWideCheckPointer(p_stKeyN, p_stKeyE, u_ElementUnion.hEntryElement, eWideKindEntryElement);
        else
            GAM_M_vWideCheckValue(p_stKeyN, p_stKeyE, u_ElementUnion.ulNumberOfSequence);
        GAM_M_vWideCheckValue(p_stKeyN, p_stKeyE, ucResult);
        GAM_M_vWideCheckValue(p_stKeyN, p_stKeyE, ucMinCounterInput);
        GAM_M_vWideCheckValue(p_stKeyN, p_stKeyE, ucMaxCounterInput);
    }
}

/* the table record by record, up to the engine's end record */
void IPT_fn_vWideCheckKeyAndPadDefine(void *_p_vNative, void *_p_vEngine)
{
    IPT_tdstKeyAndPadDefine *p_stN = (IPT_tdstKeyAndPadDefine *)_p_vNative;
    IPT_tdstKeyAndPadDefine *p_stE = (IPT_tdstKeyAndPadDefine *)_p_vEngine;

    for (;; p_stN++, p_stE++)
    {
        GAM_M_vWideCheckValue(p_stN, p_stE, uwBasedKey);
        if (SNA_fn_bWideIsSlot(SNA_fn_xWideSource(&p_stE->p_szFrenchKey)))
            GAM_M_vWideCheckPointer(p_stN, p_stE, p_szFrenchKey, eWideKindString);
        else
            GAM_M_vWideCheckValue(p_stN, p_stE, p_szFrenchKey);
        if (SNA_fn_bWideIsSlot(SNA_fn_xWideSource(&p_stE->p_szAmericanKey)))
            GAM_M_vWideCheckPointer(p_stN, p_stE, p_szAmericanKey, eWideKindString);
        else
            GAM_M_vWideCheckValue(p_stN, p_stE, p_szAmericanKey);
        if (p_stN->uwBasedKey != p_stE->uwBasedKey || p_stE->uwBasedKey == C_uwKeyAndPadEnd)
            return;
    }
}
