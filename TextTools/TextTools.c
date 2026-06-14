/***********************************************************************
 * TextTools plugin for AkelPad
 *
 * Custom text manipulation functions:
 *   TextTools::TrimLines  - Trim leading+trailing whitespace from lines
 *   TextTools::JoinLines  - Join all lines into one (newlines -> space)
 ***********************************************************************/

#include <windows.h>
#include <richedit.h>
#include "AkelEdit.h"
#include "AkelDLL.h"

// Globals
static HINSTANCE hInstanceDLL;
static HWND hMainWnd;
static HWND hWndEdit;
static BOOL bAkelEdit;

// Forward declarations
static void InitCommon(PLUGINDATA *pd);
static BOOL IsReadOnly(void);

// Identification
void __declspec(dllexport) DllAkelPadID(PLUGINVERSION *pv)
{
  pv->dwAkelDllVersion=AKELDLL;
  pv->dwExeMinVersion3x=MAKE_IDENTIFIER(-1, -1, -1, -1);
  pv->dwExeMinVersion4x=MAKE_IDENTIFIER(4, 9, 7, 0);
  pv->pPluginName="TextTools";
}

// Trim leading and trailing whitespace from all lines (or selection)
void __declspec(dllexport) TrimLines(PLUGINDATA *pd)
{
  GETTEXTRANGE gtr;
  CHARRANGE64 cr;
  wchar_t *wpText;
  wchar_t *wpResult;
  wchar_t *wpSrc;
  wchar_t *wpDst;
  INT_PTR nTextLen;

  pd->dwSupport|=PDS_NOAUTOLOAD;
  if (pd->dwSupport & PDS_GETSUPPORT)
    return;

  InitCommon(pd);
  if (IsReadOnly()) return;

  // Get selection range (or all text)
  SendMessage(hWndEdit, EM_EXGETSEL64, 0, (LPARAM)&cr);
  if (cr.cpMin == cr.cpMax)
  {
    cr.cpMin=0;
    cr.cpMax=-1;
  }

  // Get text using AkelPad API
  gtr.cpMin=cr.cpMin;
  gtr.cpMax=cr.cpMax;
  nTextLen=SendMessage(hMainWnd, AKD_GETTEXTRANGEW, (WPARAM)hWndEdit, (LPARAM)&gtr);
  if (nTextLen <= 0 || !gtr.pText) return;

  wpText=(wchar_t *)gtr.pText;

  // Allocate result buffer (same size, trimming only shrinks)
  wpResult=(wchar_t *)GlobalAlloc(GPTR, (nTextLen + 1) * sizeof(wchar_t));
  if (!wpResult)
  {
    SendMessage(hMainWnd, AKD_FREETEXT, 0, (LPARAM)gtr.pText);
    return;
  }

  wpSrc=wpText;
  wpDst=wpResult;
  while (*wpSrc)
  {
    wchar_t *wpEnd;
    wchar_t *wpTrimEnd;

    // Skip leading whitespace
    while (*wpSrc == L' ' || *wpSrc == L'\t') wpSrc++;
    // Find end of line
    wpEnd=wpSrc;
    while (*wpEnd && *wpEnd != L'\r' && *wpEnd != L'\n') wpEnd++;
    // Trim trailing whitespace
    wpTrimEnd=wpEnd;
    while (wpTrimEnd > wpSrc && (*(wpTrimEnd-1) == L' ' || *(wpTrimEnd-1) == L'\t'))
      wpTrimEnd--;
    // Copy trimmed content
    while (wpSrc < wpTrimEnd) *wpDst++=*wpSrc++;
    // Copy newline chars
    wpSrc=wpEnd;
    while (*wpSrc == L'\r' || *wpSrc == L'\n') *wpDst++=*wpSrc++;
  }
  *wpDst=L'\0';

  // Select and replace
  SendMessage(hWndEdit, EM_EXSETSEL64, 0, (LPARAM)&cr);
  SendMessage(hMainWnd, AKD_REPLACESELW, (WPARAM)hWndEdit, (LPARAM)wpResult);

  GlobalFree((HGLOBAL)wpResult);
  SendMessage(hMainWnd, AKD_FREETEXT, 0, (LPARAM)gtr.pText);
}

// Join all lines into one line (replace newlines with single space)
void __declspec(dllexport) JoinLines(PLUGINDATA *pd)
{
  GETTEXTRANGE gtr;
  CHARRANGE64 cr;
  wchar_t *wpText;
  wchar_t *wpResult;
  wchar_t *wpSrc;
  wchar_t *wpDst;
  INT_PTR nTextLen;

  pd->dwSupport|=PDS_NOAUTOLOAD;
  if (pd->dwSupport & PDS_GETSUPPORT)
    return;

  InitCommon(pd);
  if (IsReadOnly()) return;

  // Get selection range (or all text)
  SendMessage(hWndEdit, EM_EXGETSEL64, 0, (LPARAM)&cr);
  if (cr.cpMin == cr.cpMax)
  {
    cr.cpMin=0;
    cr.cpMax=-1;
  }

  // Get text using AkelPad API
  gtr.cpMin=cr.cpMin;
  gtr.cpMax=cr.cpMax;
  nTextLen=SendMessage(hMainWnd, AKD_GETTEXTRANGEW, (WPARAM)hWndEdit, (LPARAM)&gtr);
  if (nTextLen <= 0 || !gtr.pText) return;

  wpText=(wchar_t *)gtr.pText;

  // Allocate result buffer
  wpResult=(wchar_t *)GlobalAlloc(GPTR, (nTextLen + 1) * sizeof(wchar_t));
  if (!wpResult)
  {
    SendMessage(hMainWnd, AKD_FREETEXT, 0, (LPARAM)gtr.pText);
    return;
  }

  wpSrc=wpText;
  wpDst=wpResult;
  while (*wpSrc)
  {
    if (*wpSrc == L'\r' || *wpSrc == L'\n')
    {
      // Skip all consecutive newline chars
      while (*wpSrc == L'\r' || *wpSrc == L'\n') wpSrc++;
      // Replace with single space (unless at end)
      if (*wpSrc) *wpDst++=L' ';
    }
    else
    {
      *wpDst++=*wpSrc++;
    }
  }
  *wpDst=L'\0';

  // Select and replace
  SendMessage(hWndEdit, EM_EXSETSEL64, 0, (LPARAM)&cr);
  SendMessage(hMainWnd, AKD_REPLACESELW, (WPARAM)hWndEdit, (LPARAM)wpResult);

  GlobalFree((HGLOBAL)wpResult);
  SendMessage(hMainWnd, AKD_FREETEXT, 0, (LPARAM)gtr.pText);
}

// Init common data from PLUGINDATA
static void InitCommon(PLUGINDATA *pd)
{
  hInstanceDLL=pd->hInstanceDLL;
  hMainWnd=pd->hMainWnd;
  hWndEdit=pd->hWndEdit;
  bAkelEdit=pd->bAkelEdit;
}

// Check if current document is read-only
static BOOL IsReadOnly(void)
{
  EDITINFO ei;
  if (SendMessage(hMainWnd, AKD_GETEDITINFO, (WPARAM)hWndEdit, (LPARAM)&ei))
    return ei.bReadOnly;
  return FALSE;
}

// Detect end-of-line style of the buffer: returns "\r\n", "\r", or "\n"
static const wchar_t* DetectEOL(const wchar_t *wp)
{
  const wchar_t *p=wp;
  while (*p)
  {
    if (*p == L'\r') return (*(p+1) == L'\n') ? L"\r\n" : L"\r";
    if (*p == L'\n') return L"\n";
    p++;
  }
  return L"\r\n";
}

// Move the current line or selected block up (nDir=-1) or down (nDir=+1)
static void MoveLines(int nDir)
{
  GETTEXTRANGE gtr;
  CHARRANGE64 cr;
  CHARRANGE64 crNew;
  wchar_t *wp;
  wchar_t *wpOut;
  INT_PTR nLen, p;
  static INT_PTR aStart[8192];
  static INT_PTR aEnd[8192];
  static INT_PTR aNext[8192];
  static int order[8192];
  int nLines=0, nOrder=0;
  int nFirst, nLast, i, k, oi, blockPos, blockCount;
  INT_PTR regionStart, regionEnd, outLen, newBlockStart, newBlockEnd;
  const wchar_t *wszEOL;
  BOOL bRegionHadEOL;

  if (IsReadOnly()) return;

  SendMessage(hWndEdit, EM_EXGETSEL64, 0, (LPARAM)&cr);

  gtr.cpMin=0;
  gtr.cpMax=-1;
  nLen=SendMessage(hMainWnd, AKD_GETTEXTRANGEW, (WPARAM)hWndEdit, (LPARAM)&gtr);
  if (nLen <= 0 || !gtr.pText) return;
  wp=(wchar_t *)gtr.pText;
  wszEOL=DetectEOL(wp);

  // Build line table
  p=0;
  while (nLines < 8192)
  {
    INT_PTR s=p;
    while (p < nLen && wp[p] != L'\r' && wp[p] != L'\n') p++;
    aStart[nLines]=s;
    aEnd[nLines]=p;
    if (p < nLen)
    {
      if (wp[p] == L'\r' && p+1 < nLen && wp[p+1] == L'\n') p+=2;
      else p+=1;
    }
    aNext[nLines]=p;
    nLines++;
    if (p >= nLen) break;
  }

  // Find first/last line covered by the selection
  nFirst=0; nLast=0;
  for (i=0; i < nLines; i++)
  {
    if (cr.cpMin >= aStart[i] && cr.cpMin <= aEnd[i]) { nFirst=i; break; }
    if (i+1 < nLines && cr.cpMin < aStart[i+1]) { nFirst=i; break; }
  }
  for (i=nFirst; i < nLines; i++)
  {
    nLast=i;
    if (cr.cpMax <= aNext[i]) break;
  }
  if (nLast > nFirst && cr.cpMax == aStart[nLast]) nLast--;

  blockCount=nLast - nFirst + 1;

  // Build the reordered list of line indices for the affected region
  if (nDir < 0)
  {
    if (nFirst == 0) { SendMessage(hMainWnd, AKD_FREETEXT, 0, (LPARAM)gtr.pText); return; }
    regionStart=aStart[nFirst-1];
    regionEnd=aNext[nLast];
    bRegionHadEOL=(aEnd[nLast] != aNext[nLast]);
    for (k=nFirst; k <= nLast; k++) order[nOrder++]=k;   // block first
    order[nOrder++]=nFirst-1;                            // prev line after
    blockPos=0;
  }
  else
  {
    if (nLast >= nLines-1) { SendMessage(hMainWnd, AKD_FREETEXT, 0, (LPARAM)gtr.pText); return; }
    regionStart=aStart[nFirst];
    regionEnd=aNext[nLast+1];
    bRegionHadEOL=(aEnd[nLast+1] != aNext[nLast+1]);
    order[nOrder++]=nLast+1;                             // next line first
    for (k=nFirst; k <= nLast; k++) order[nOrder++]=k;   // block after
    blockPos=1;
  }

  // Emit reordered region
  wpOut=(wchar_t *)GlobalAlloc(GPTR, (regionEnd - regionStart + 16) * sizeof(wchar_t));
  if (!wpOut) { SendMessage(hMainWnd, AKD_FREETEXT, 0, (LPARAM)gtr.pText); return; }
  outLen=0;
  newBlockStart=regionStart;
  newBlockEnd=regionStart;
  for (oi=0; oi < nOrder; oi++)
  {
    INT_PTR len;
    k=order[oi];
    len=aEnd[k]-aStart[k];
    if (oi == blockPos) newBlockStart=regionStart + outLen;
    for (i=0; i < len; i++) wpOut[outLen++]=wp[aStart[k]+i];
    if (oi == blockPos + blockCount - 1) newBlockEnd=regionStart + outLen;
    if (oi < nOrder-1) { const wchar_t *e=wszEOL; while (*e) wpOut[outLen++]=*e++; }
    else if (bRegionHadEOL) { const wchar_t *e=wszEOL; while (*e) wpOut[outLen++]=*e++; }
  }
  wpOut[outLen]=L'\0';

  // Replace region
  crNew.cpMin=regionStart;
  crNew.cpMax=regionEnd;
  SendMessage(hWndEdit, EM_EXSETSEL64, 0, (LPARAM)&crNew);
  SendMessage(hMainWnd, AKD_REPLACESELW, (WPARAM)hWndEdit, (LPARAM)wpOut);

  // Select the moved block
  crNew.cpMin=newBlockStart;
  crNew.cpMax=newBlockEnd;
  SendMessage(hWndEdit, EM_EXSETSEL64, 0, (LPARAM)&crNew);

  GlobalFree((HGLOBAL)wpOut);
  SendMessage(hMainWnd, AKD_FREETEXT, 0, (LPARAM)gtr.pText);
}

void __declspec(dllexport) MoveLinesUp(PLUGINDATA *pd)
{
  pd->dwSupport|=PDS_NOAUTOLOAD;
  if (pd->dwSupport & PDS_GETSUPPORT) return;
  InitCommon(pd);
  MoveLines(-1);
}

void __declspec(dllexport) MoveLinesDown(PLUGINDATA *pd)
{
  pd->dwSupport|=PDS_NOAUTOLOAD;
  if (pd->dwSupport & PDS_GETSUPPORT) return;
  InitCommon(pd);
  MoveLines(+1);
}

// Strip the first character of the current line or each line in the selection
void __declspec(dllexport) StripFirstChar(PLUGINDATA *pd)
{
  GETTEXTRANGE gtr;
  CHARRANGE64 cr;
  CHARRANGE64 crNew;
  wchar_t *wp;
  wchar_t *wpOut;
  INT_PTR nLen, p, outLen;
  BOOL bLineStart;

  pd->dwSupport|=PDS_NOAUTOLOAD;
  if (pd->dwSupport & PDS_GETSUPPORT) return;
  InitCommon(pd);
  if (IsReadOnly()) return;

  SendMessage(hWndEdit, EM_EXGETSEL64, 0, (LPARAM)&cr);

  // If nothing selected, operate on the whole current line
  if (cr.cpMin == cr.cpMax)
  {
    // Expand to current line
    CHARRANGE64 crLine;
    INT_PTR nLineStart, nLineEnd;
    gtr.cpMin=0; gtr.cpMax=-1;
    nLen=SendMessage(hMainWnd, AKD_GETTEXTRANGEW, (WPARAM)hWndEdit, (LPARAM)&gtr);
    if (nLen <= 0 || !gtr.pText) return;
    wp=(wchar_t *)gtr.pText;
    nLineStart=cr.cpMin;
    while (nLineStart > 0 && wp[nLineStart-1] != L'\r' && wp[nLineStart-1] != L'\n') nLineStart--;
    nLineEnd=cr.cpMin;
    while (nLineEnd < nLen && wp[nLineEnd] != L'\r' && wp[nLineEnd] != L'\n') nLineEnd++;
    if (nLineEnd > nLineStart)
    {
      // Remove first char of this line
      crNew.cpMin=nLineStart;
      crNew.cpMax=nLineStart+1;
      SendMessage(hWndEdit, EM_EXSETSEL64, 0, (LPARAM)&crNew);
      SendMessage(hMainWnd, AKD_REPLACESELW, (WPARAM)hWndEdit, (LPARAM)L"");
    }
    SendMessage(hMainWnd, AKD_FREETEXT, 0, (LPARAM)gtr.pText);
    return;
  }

  // Selection: strip first char of every line in the range
  gtr.cpMin=cr.cpMin;
  gtr.cpMax=cr.cpMax;
  nLen=SendMessage(hMainWnd, AKD_GETTEXTRANGEW, (WPARAM)hWndEdit, (LPARAM)&gtr);
  if (nLen <= 0 || !gtr.pText) return;
  wp=(wchar_t *)gtr.pText;

  wpOut=(wchar_t *)GlobalAlloc(GPTR, (nLen + 1) * sizeof(wchar_t));
  if (!wpOut) { SendMessage(hMainWnd, AKD_FREETEXT, 0, (LPARAM)gtr.pText); return; }

  outLen=0;
  bLineStart=TRUE;
  for (p=0; p < nLen; p++)
  {
    if (bLineStart && wp[p] != L'\r' && wp[p] != L'\n')
    {
      // skip this first character of the line
      bLineStart=FALSE;
      continue;
    }
    if (wp[p] == L'\r' || wp[p] == L'\n')
      bLineStart=TRUE;
    else
      bLineStart=FALSE;
    wpOut[outLen++]=wp[p];
  }
  wpOut[outLen]=L'\0';

  SendMessage(hWndEdit, EM_EXSETSEL64, 0, (LPARAM)&cr);
  SendMessage(hMainWnd, AKD_REPLACESELW, (WPARAM)hWndEdit, (LPARAM)wpOut);
  // Reselect the modified region
  crNew.cpMin=cr.cpMin;
  crNew.cpMax=cr.cpMin + outLen;
  SendMessage(hWndEdit, EM_EXSETSEL64, 0, (LPARAM)&crNew);

  GlobalFree((HGLOBAL)wpOut);
  SendMessage(hMainWnd, AKD_FREETEXT, 0, (LPARAM)gtr.pText);
}

// DLL entry point
BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
  if (fdwReason == DLL_PROCESS_ATTACH)
    hInstanceDLL=hinstDLL;
  return TRUE;
}
