/***********************************************************************
 * AutoFile plugin for AkelPad
 *
 * Auto-names new (untitled) documents to a working folder using a
 * configurable naming pattern.
 *
 * Pattern tokens:
 *   %Y = year (2026)    %y = year (26)
 *   %m = month (01-12)  %d = day (01-31)
 *   %H = hour (00-23)   %M = minute (00-59)  %S = second (00-59)
 *   #  = sequence counter (### = 001, #### = 0001)
 *
 * Default pattern: note-%Y-%m-%d-###
 *
 * Functions:
 *   AutoFile::Main     - activate/deactivate (stays resident)
 *   AutoFile::Settings - configure folder, pattern, extension
 ***********************************************************************/

#include <windows.h>
#include <shlobj.h>
#include <richedit.h>
#include "AkelDLL.h"

// Resource IDs
#define IDD_SETTINGS     101
#define IDC_FOLDER_PATH  1001
#define IDC_BROWSE       1002
#define IDC_PATTERN      1003
#define IDC_EXTENSION    1004
#define IDC_PREVIEW      1005

// Globals
static HINSTANCE hInstanceDLL;
static HWND hMainWnd;
static HWND hWndEdit;
static WNDPROCDATA *NewMainProcData=NULL;
static BOOL bInitialized=FALSE;
static int nMDI;

static wchar_t wszWorkFolder[MAX_PATH]=L"";
static wchar_t wszPattern[256]=L"note-%Y-%m-%d-###";
static wchar_t wszExtension[32]=L".txt";

// Forward declarations
static LRESULT CALLBACK NewMainProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
static BOOL CALLBACK SettingsDlgProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
static void LoadSettings(void);
static void SaveSettings(void);
static void AutoNameNewFile(void);
static void ExpandPattern(const wchar_t *wszPat, const wchar_t *wszFolder, const wchar_t *wszExt, wchar_t *wszOut, int nOutMax);
static int GetNextSequence(const wchar_t *wszFolder, const wchar_t *wszPrefix, int nDigits, const wchar_t *wszSuffix);
static void GeneratePreview(const wchar_t *wszPat, const wchar_t *wszExt, wchar_t *wszOut, int nOutMax);

// Identification
void __declspec(dllexport) DllAkelPadID(PLUGINVERSION *pv)
{
  pv->dwAkelDllVersion=AKELDLL;
  pv->dwExeMinVersion3x=MAKE_IDENTIFIER(-1, -1, -1, -1);
  pv->dwExeMinVersion4x=MAKE_IDENTIFIER(4, 9, 7, 0);
  pv->pPluginName="AutoFile";
}

// Main - activate/deactivate
void __declspec(dllexport) Main(PLUGINDATA *pd)
{
  pd->dwSupport|=PDS_SUPPORTALL;
  if (pd->dwSupport & PDS_GETSUPPORT)
    return;

  hInstanceDLL=pd->hInstanceDLL;
  hMainWnd=pd->hMainWnd;
  hWndEdit=pd->hWndEdit;
  nMDI=pd->nMDI;

  if (bInitialized)
  {
    if (NewMainProcData)
    {
      SendMessage(hMainWnd, AKD_SETMAINPROC, (WPARAM)NULL, (LPARAM)&NewMainProcData);
      NewMainProcData=NULL;
    }
    bInitialized=FALSE;
    pd->nUnload=UD_UNLOAD;
  }
  else
  {
    LoadSettings();

    // Default folder
    if (wszWorkFolder[0] == L'\0')
    {
      wchar_t wszDir[MAX_PATH];
      SendMessage(hMainWnd, AKD_GETMAININFO, MI_AKELDIRW, (LPARAM)wszDir);
      lstrcatW(wszDir, L"\\AutoFile");
      lstrcpyW(wszWorkFolder, wszDir);
      SaveSettings();
    }
    CreateDirectoryW(wszWorkFolder, NULL);

    // Subclass
    SendMessage(hMainWnd, AKD_SETMAINPROC, (WPARAM)NewMainProc, (LPARAM)&NewMainProcData);

    // Handle already-open untitled doc (startup case) - post delayed
    PostMessage(hMainWnd, WM_USER + 999, 0, 0);

    bInitialized=TRUE;
    pd->nUnload=UD_NONUNLOAD_ACTIVE;
  }
}

// Settings dialog
void __declspec(dllexport) Settings(PLUGINDATA *pd)
{
  pd->dwSupport|=PDS_NOAUTOLOAD;
  if (pd->dwSupport & PDS_GETSUPPORT)
    return;

  hInstanceDLL=pd->hInstanceDLL;
  hMainWnd=pd->hMainWnd;

  LoadSettings();
  DialogBoxW(hInstanceDLL, MAKEINTRESOURCEW(IDD_SETTINGS), hMainWnd, (DLGPROC)SettingsDlgProc);

  if (pd->bInMemory) pd->nUnload=UD_NONUNLOAD_NONACTIVE;
}

// Subclassed proc
static LRESULT CALLBACK NewMainProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
  if (uMsg == WM_COMMAND && LOWORD(wParam) == IDM_FILE_NEW)
  {
    LRESULT result=NewMainProcData->NextProc(hWnd, uMsg, wParam, lParam);
    AutoNameNewFile();
    return result;
  }
  if (uMsg == WM_USER + 999)
  {
    // Delayed startup auto-name
    AutoNameNewFile();
    return 0;
  }
  return NewMainProcData->NextProc(hWnd, uMsg, wParam, lParam);
}

// Auto-name current untitled file
static void AutoNameNewFile(void)
{
  EDITINFO ei;
  wchar_t wszFilePath[MAX_PATH];

  if (!SendMessage(hMainWnd, AKD_GETEDITINFO, (WPARAM)NULL, (LPARAM)&ei))
    return;
  if (ei.wszFile && ei.wszFile[0] != L'\0')
    return;

  CreateDirectoryW(wszWorkFolder, NULL);
  ExpandPattern(wszPattern, wszWorkFolder, wszExtension, wszFilePath, MAX_PATH);

  // Save
  {
    SAVEDOCUMENTW sd;
    sd.pFile=wszFilePath;
    sd.nCodePage=65001;
    sd.bBOM=FALSE;
    sd.dwFlags=SD_UPDATE;
    sd.hDoc=NULL;
    SendMessage(hMainWnd, AKD_SAVEDOCUMENTW, (WPARAM)NULL, (LPARAM)&sd);
  }
}

// Expand pattern into a full file path
static void ExpandPattern(const wchar_t *wszPat, const wchar_t *wszFolder, const wchar_t *wszExt, wchar_t *wszOut, int nOutMax)
{
  SYSTEMTIME st;
  wchar_t wszName[256];
  wchar_t wszPrefix[256]=L"";
  wchar_t wszSuffix[256]=L"";
  wchar_t *wpDst=wszName;
  const wchar_t *wpSrc=wszPat;
  int nHashStart=-1;
  int nDigits=0;

  GetLocalTime(&st);

  // First pass: expand date tokens, find # sequence
  while (*wpSrc && (wpDst - wszName) < 250)
  {
    if (*wpSrc == L'%' && *(wpSrc+1))
    {
      wchar_t c=*(wpSrc+1);
      wchar_t buf[8];
      switch (c)
      {
        case L'Y': wsprintfW(buf, L"%04d", st.wYear); break;
        case L'y': wsprintfW(buf, L"%02d", st.wYear % 100); break;
        case L'm': wsprintfW(buf, L"%02d", st.wMonth); break;
        case L'd': wsprintfW(buf, L"%02d", st.wDay); break;
        case L'H': wsprintfW(buf, L"%02d", st.wHour); break;
        case L'M': wsprintfW(buf, L"%02d", st.wMinute); break;
        case L'S': wsprintfW(buf, L"%02d", st.wSecond); break;
        default: buf[0]=L'%'; buf[1]=c; buf[2]=L'\0'; break;
      }
      {
        wchar_t *bp=buf;
        while (*bp) *wpDst++=*bp++;
      }
      wpSrc+=2;
    }
    else if (*wpSrc == L'#')
    {
      if (nHashStart < 0) nHashStart=(int)(wpDst - wszName);
      nDigits++;
      *wpDst++=L'#';
      wpSrc++;
    }
    else
    {
      *wpDst++=*wpSrc++;
    }
  }
  *wpDst=L'\0';

  // If pattern has counter
  if (nDigits > 0)
  {
    int nSeq;
    wchar_t wszSeq[16];
    int i;

    // Split into prefix and suffix around the #'s
    lstrcpynW(wszPrefix, wszName, nHashStart + 1);
    lstrcpyW(wszSuffix, wszName + nHashStart + nDigits);

    nSeq=GetNextSequence(wszFolder, wszPrefix, nDigits, wszSuffix);

    // Format sequence with zero-padding
    wsprintfW(wszSeq, L"%d", nSeq);
    // Pad with leading zeros
    {
      int nLen=lstrlenW(wszSeq);
      if (nLen < nDigits)
      {
        wchar_t wszPad[16]=L"";
        for (i=0; i < nDigits - nLen; i++) wszPad[i]=L'0';
        wszPad[i]=L'\0';
        lstrcatW(wszPad, wszSeq);
        lstrcpyW(wszSeq, wszPad);
      }
    }

    // Build full path: folder\prefix + seq + suffix + ext
    lstrcpyW(wszOut, wszFolder);
    lstrcatW(wszOut, L"\\");
    lstrcatW(wszOut, wszPrefix);
    lstrcatW(wszOut, wszSeq);
    lstrcatW(wszOut, wszSuffix);
    lstrcatW(wszOut, wszExt);
  }
  else
  {
    lstrcpyW(wszOut, wszFolder);
    lstrcatW(wszOut, L"\\");
    lstrcatW(wszOut, wszName);
    lstrcatW(wszOut, wszExt);
  }
}

// Find next sequence number by scanning existing files
static int GetNextSequence(const wchar_t *wszFolder, const wchar_t *wszPrefix, int nDigits, const wchar_t *wszSuffix)
{
  WIN32_FIND_DATAW fd;
  HANDLE hFind;
  wchar_t wszSearch[MAX_PATH];
  int nPrefixLen=lstrlenW(wszPrefix);
  int nMax=0;

  wsprintfW(wszSearch, L"%s\\%s*%s*", wszFolder, wszPrefix, wszSuffix);
  hFind=FindFirstFileW(wszSearch, &fd);
  if (hFind != INVALID_HANDLE_VALUE)
  {
    do {
      if (lstrlenW(fd.cFileName) > nPrefixLen)
      {
        const wchar_t *p=fd.cFileName + nPrefixLen;
        int nVal=0;
        while (*p >= L'0' && *p <= L'9')
        {
          nVal=nVal * 10 + (*p - L'0');
          p++;
        }
        if (nVal > nMax) nMax=nVal;
      }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
  }
  return nMax + 1;
}

// Generate preview filename (for settings dialog)
static void GeneratePreview(const wchar_t *wszPat, const wchar_t *wszExt, wchar_t *wszOut, int nOutMax)
{
  SYSTEMTIME st;
  wchar_t *wpDst=wszOut;
  const wchar_t *wpSrc=wszPat;
  int nLimit=nOutMax - 10;

  GetLocalTime(&st);

  while (*wpSrc && (wpDst - wszOut) < nLimit)
  {
    if (*wpSrc == L'%' && *(wpSrc+1))
    {
      wchar_t c=*(wpSrc+1);
      wchar_t buf[8];
      switch (c)
      {
        case L'Y': wsprintfW(buf, L"%04d", st.wYear); break;
        case L'y': wsprintfW(buf, L"%02d", st.wYear % 100); break;
        case L'm': wsprintfW(buf, L"%02d", st.wMonth); break;
        case L'd': wsprintfW(buf, L"%02d", st.wDay); break;
        case L'H': wsprintfW(buf, L"%02d", st.wHour); break;
        case L'M': wsprintfW(buf, L"%02d", st.wMinute); break;
        case L'S': wsprintfW(buf, L"%02d", st.wSecond); break;
        default: buf[0]=L'%'; buf[1]=c; buf[2]=L'\0'; break;
      }
      { wchar_t *bp=buf; while (*bp) *wpDst++=*bp++; }
      wpSrc+=2;
    }
    else if (*wpSrc == L'#')
    {
      *wpDst++=L'0';
      if (*(wpSrc+1) != L'#') *wpDst++=L'1';
      else while (*wpSrc == L'#') { *wpDst++=L'0'; wpSrc++; }
      if (*wpSrc != L'#') { /* done */ }
      else wpSrc++;
      // simplify: just replace all # with 001 representation
      continue;
    }
    else
    {
      *wpDst++=*wpSrc++;
    }
  }
  // Append extension
  { const wchar_t *e=wszExt; while (*e) *wpDst++=*e++; }
  *wpDst=L'\0';
}

// Load settings
static void LoadSettings(void)
{
  PLUGINOPTIONW po;
  HANDLE hOptions;

  if (hOptions=(HANDLE)SendMessage(hMainWnd, AKD_BEGINOPTIONSW, POB_READ, (LPARAM)L"AutoFile"))
  {
    po.pOptionName=L"WorkFolder";
    po.dwType=PO_STRING;
    po.lpData=(LPBYTE)wszWorkFolder;
    po.dwData=MAX_PATH * sizeof(wchar_t);
    SendMessage(hMainWnd, AKD_OPTIONW, (WPARAM)hOptions, (LPARAM)&po);

    po.pOptionName=L"Pattern";
    po.dwType=PO_STRING;
    po.lpData=(LPBYTE)wszPattern;
    po.dwData=256 * sizeof(wchar_t);
    SendMessage(hMainWnd, AKD_OPTIONW, (WPARAM)hOptions, (LPARAM)&po);

    po.pOptionName=L"Extension";
    po.dwType=PO_STRING;
    po.lpData=(LPBYTE)wszExtension;
    po.dwData=32 * sizeof(wchar_t);
    SendMessage(hMainWnd, AKD_OPTIONW, (WPARAM)hOptions, (LPARAM)&po);

    SendMessage(hMainWnd, AKD_ENDOPTIONS, (WPARAM)hOptions, 0);
  }
}

// Save settings
static void SaveSettings(void)
{
  PLUGINOPTIONW po;
  HANDLE hOptions;

  if (hOptions=(HANDLE)SendMessage(hMainWnd, AKD_BEGINOPTIONSW, POB_SAVE, (LPARAM)L"AutoFile"))
  {
    po.pOptionName=L"WorkFolder";
    po.dwType=PO_STRING;
    po.lpData=(LPBYTE)wszWorkFolder;
    po.dwData=(lstrlenW(wszWorkFolder) + 1) * sizeof(wchar_t);
    SendMessage(hMainWnd, AKD_OPTIONW, (WPARAM)hOptions, (LPARAM)&po);

    po.pOptionName=L"Pattern";
    po.dwType=PO_STRING;
    po.lpData=(LPBYTE)wszPattern;
    po.dwData=(lstrlenW(wszPattern) + 1) * sizeof(wchar_t);
    SendMessage(hMainWnd, AKD_OPTIONW, (WPARAM)hOptions, (LPARAM)&po);

    po.pOptionName=L"Extension";
    po.dwType=PO_STRING;
    po.lpData=(LPBYTE)wszExtension;
    po.dwData=(lstrlenW(wszExtension) + 1) * sizeof(wchar_t);
    SendMessage(hMainWnd, AKD_OPTIONW, (WPARAM)hOptions, (LPARAM)&po);

    SendMessage(hMainWnd, AKD_ENDOPTIONS, (WPARAM)hOptions, 0);
  }
}

// Settings dialog
static BOOL CALLBACK SettingsDlgProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
  if (uMsg == WM_INITDIALOG)
  {
    wchar_t wszPreview[256];
    SetDlgItemTextW(hDlg, IDC_FOLDER_PATH, wszWorkFolder);
    SetDlgItemTextW(hDlg, IDC_PATTERN, wszPattern);
    SetDlgItemTextW(hDlg, IDC_EXTENSION, wszExtension);
    GeneratePreview(wszPattern, wszExtension, wszPreview, 256);
    SetDlgItemTextW(hDlg, IDC_PREVIEW, wszPreview);
    return TRUE;
  }
  if (uMsg == WM_COMMAND)
  {
    if (LOWORD(wParam) == IDC_BROWSE)
    {
      BROWSEINFOW bi={0};
      LPITEMIDLIST pidl;
      bi.hwndOwner=hDlg;
      bi.lpszTitle=L"Select AutoFile working folder";
      bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
      pidl=SHBrowseForFolderW(&bi);
      if (pidl)
      {
        wchar_t wszPath[MAX_PATH];
        SHGetPathFromIDListW(pidl, wszPath);
        SetDlgItemTextW(hDlg, IDC_FOLDER_PATH, wszPath);
        CoTaskMemFree(pidl);
      }
      return TRUE;
    }
    if (LOWORD(wParam) == IDC_PATTERN && HIWORD(wParam) == EN_CHANGE)
    {
      wchar_t wszPat[256], wszExt[32], wszPreview[256];
      GetDlgItemTextW(hDlg, IDC_PATTERN, wszPat, 256);
      GetDlgItemTextW(hDlg, IDC_EXTENSION, wszExt, 32);
      GeneratePreview(wszPat, wszExt, wszPreview, 256);
      SetDlgItemTextW(hDlg, IDC_PREVIEW, wszPreview);
      return TRUE;
    }
    if (LOWORD(wParam) == IDOK)
    {
      GetDlgItemTextW(hDlg, IDC_FOLDER_PATH, wszWorkFolder, MAX_PATH);
      GetDlgItemTextW(hDlg, IDC_PATTERN, wszPattern, 256);
      GetDlgItemTextW(hDlg, IDC_EXTENSION, wszExtension, 32);
      SaveSettings();
      CreateDirectoryW(wszWorkFolder, NULL);
      EndDialog(hDlg, 1);
      return TRUE;
    }
    if (LOWORD(wParam) == IDCANCEL)
    {
      EndDialog(hDlg, 0);
      return TRUE;
    }
  }
  return FALSE;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
  if (fdwReason == DLL_PROCESS_ATTACH)
    hInstanceDLL=hinstDLL;
  return TRUE;
}
