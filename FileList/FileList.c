/***********************************************************************
 * FileList plugin for AkelPad - Docked sidebar (Explorer-style)
 ***********************************************************************/

#include <windows.h>
#include <commctrl.h>
#include <richedit.h>
#include "AkelEdit.h"
#include "AkelDLL.h"

#define IDD_FILELIST   101
#define IDC_LISTBOX    1001
#define IDC_CLOSE      1002
#define IDC_TITLE      1003
#define AKDLL_REFRESH  (WM_USER + 104)

#define IDM_CTX_CLOSE     1
#define IDM_CTX_SAVE      2
#define IDM_CTX_EXPLORER  3

#define IDM_FILE_SAVE_CMD         4105
#define IDM_WINDOW_FRAMECLOSE_CMD 4318

static HINSTANCE hInstanceDLL;
static HWND hMainWnd;
static HWND hWndDock=NULL;
static HWND hWndListBox=NULL;
static DOCK *dkFileList=NULL;
static WNDPROCDATA *NewMainProcData=NULL;
static BOOL bInitMain=FALSE;
static BOOL bUpdating=FALSE;
static int nDockSide=DKS_LEFT;
static RECT rcDockRect={0, 0, 180, 400};

static void DoRefresh(void);
static BOOL CALLBACK DockDlgProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
static LRESULT CALLBACK NewMainProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
static void LoadWidth(void);
static void SaveWidth(void);

static void LoadWidth(void)
{
  PLUGINOPTIONW po;
  HANDLE hOpt;
  DWORD dwWidth=180;
  if (hOpt=(HANDLE)SendMessage(hMainWnd, AKD_BEGINOPTIONSW, POB_READ, (LPARAM)L"FileList"))
  {
    po.pOptionName=L"Width";
    po.dwType=PO_DWORD;
    po.lpData=(LPBYTE)&dwWidth;
    po.dwData=sizeof(DWORD);
    SendMessage(hMainWnd, AKD_OPTIONW, (WPARAM)hOpt, (LPARAM)&po);
    SendMessage(hMainWnd, AKD_ENDOPTIONS, (WPARAM)hOpt, 0);
  }
  if (dwWidth < 60) dwWidth=180;
  rcDockRect.right=dwWidth;
  rcDockRect.bottom=400;
}

static void SaveWidth(void)
{
  PLUGINOPTIONW po;
  HANDLE hOpt;
  DWORD dwWidth;
  if (!dkFileList) return;
  dwWidth=dkFileList->rcSize.right;
  if (dwWidth < 60) return;
  if (hOpt=(HANDLE)SendMessage(hMainWnd, AKD_BEGINOPTIONSW, POB_SAVE, (LPARAM)L"FileList"))
  {
    po.pOptionName=L"Width";
    po.dwType=PO_DWORD;
    po.lpData=(LPBYTE)&dwWidth;
    po.dwData=sizeof(DWORD);
    SendMessage(hMainWnd, AKD_OPTIONW, (WPARAM)hOpt, (LPARAM)&po);
    SendMessage(hMainWnd, AKD_ENDOPTIONS, (WPARAM)hOpt, 0);
  }
}

void __declspec(dllexport) DllAkelPadID(PLUGINVERSION *pv)
{
  pv->dwAkelDllVersion=AKELDLL;
  pv->dwExeMinVersion3x=MAKE_IDENTIFIER(-1, -1, -1, -1);
  pv->dwExeMinVersion4x=MAKE_IDENTIFIER(4, 9, 7, 0);
  pv->pPluginName="FileList";
}

void __declspec(dllexport) Main(PLUGINDATA *pd)
{
  pd->dwSupport|=PDS_SUPPORTALL;
  if (pd->dwSupport & PDS_GETSUPPORT)
    return;

  hInstanceDLL=pd->hInstanceDLL;
  hMainWnd=pd->hMainWnd;

  if (bInitMain)
  {
    if (hWndDock)
      SendMessage(hWndDock, WM_COMMAND, IDCANCEL, 0);
    pd->nUnload=UD_NONUNLOAD_NONACTIVE;
  }
  else
  {
    DOCK dk;

    bInitMain=TRUE;
    NewMainProcData=NULL;
    SendMessage(hMainWnd, AKD_SETMAINPROC, (WPARAM)NewMainProc, (LPARAM)&NewMainProcData);

    LoadWidth();
    memset(&dk, 0, sizeof(DOCK));
    dk.dwFlags=DKF_DRAGDROP;
    dk.nSide=nDockSide;
    dk.rcSize=rcDockRect;

    if (dkFileList=(DOCK *)SendMessage(hMainWnd, AKD_DOCK, DK_ADD, (LPARAM)&dk))
    {
      hWndDock=CreateDialogW(hInstanceDLL, MAKEINTRESOURCEW(IDD_FILELIST), hMainWnd, (DLGPROC)DockDlgProc);
      if (hWndDock)
      {
        if (!dkFileList->rcSize.right || !dkFileList->rcSize.bottom)
        {
          GetWindowRect(hWndDock, &dkFileList->rcSize);
          dkFileList->rcSize.right-=dkFileList->rcSize.left;
          dkFileList->rcSize.bottom-=dkFileList->rcSize.top;
          dkFileList->rcSize.left=0;
          dkFileList->rcSize.top=0;
        }
        dkFileList->hWnd=hWndDock;
        SendMessage(hMainWnd, AKD_DOCK, DK_SUBCLASS, (LPARAM)dkFileList);
        SendMessage(hMainWnd, AKD_DOCK, DK_SHOW, (LPARAM)dkFileList);
        PostMessage(hWndDock, AKDLL_REFRESH, 0, 0);
      }
    }
    pd->nUnload=UD_NONUNLOAD_ACTIVE;
  }
}

static LRESULT CALLBACK NewMainProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
  LRESULT lResult=NewMainProcData->NextProc(hWnd, uMsg, wParam, lParam);

  if (uMsg == AKDN_DOCK_RESIZE)
  {
    if (dkFileList && (DOCK *)wParam == dkFileList)
      SaveWidth();
  }
  else if (hWndDock && !bUpdating)
  {
    if (uMsg == AKDN_FRAME_ACTIVATE || uMsg == AKDN_FRAME_DESTROY ||
        uMsg == AKDN_FRAME_NOWINDOWS || uMsg == AKDN_POSTDOCUMENT_FINISH ||
        uMsg == AKDN_OPENDOCUMENT_FINISH || uMsg == AKDN_SAVEDOCUMENT_FINISH)
    {
      DoRefresh();
    }
  }
  return lResult;
}

static void DoRefresh(void)
{
  HWND hTab;
  int nCount, nCurSel, i;

  if (!hWndListBox) return;
  bUpdating=TRUE;

  hTab=(HWND)SendMessage(hMainWnd, AKD_GETMAININFO, MI_WNDTAB, 0);
  if (!hTab) { bUpdating=FALSE; return; }

  nCount=(int)SendMessage(hTab, TCM_GETITEMCOUNT, 0, 0);
  nCurSel=(int)SendMessage(hTab, TCM_GETCURSEL, 0, 0);

  SendMessageW(hWndListBox, WM_SETREDRAW, FALSE, 0);
  SendMessageW(hWndListBox, LB_RESETCONTENT, 0, 0);

  for (i=0; i < nCount && i < 200; i++)
  {
    wchar_t wszText[MAX_PATH]=L"";
    TCITEMW tci;
    tci.mask=TCIF_TEXT;
    tci.pszText=wszText;
    tci.cchTextMax=MAX_PATH;

    if (SendMessageW(hTab, TCM_GETITEMW, i, (LPARAM)&tci))
    {
      if (wszText[0] == L'\0') lstrcpyW(wszText, L"(untitled)");
    }
    else
      lstrcpyW(wszText, L"(untitled)");

    SendMessageW(hWndListBox, LB_ADDSTRING, 0, (LPARAM)wszText);
  }

  if (nCurSel >= 0)
    SendMessageW(hWndListBox, LB_SETCURSEL, nCurSel, 0);

  SendMessageW(hWndListBox, WM_SETREDRAW, TRUE, 0);
  InvalidateRect(hWndListBox, NULL, TRUE);
  bUpdating=FALSE;
}

// Activate the tab at the given listbox index
static void SwitchToTab(int nIndex)
{
  HWND hTab=(HWND)SendMessage(hMainWnd, AKD_GETMAININFO, MI_WNDTAB, 0);
  if (hTab)
  {
    NMHDR nm;
    bUpdating=TRUE;
    SendMessage(hTab, TCM_SETCURSEL, nIndex, 0);
    nm.hwndFrom=hTab;
    nm.idFrom=GetDlgCtrlID(hTab);
    nm.code=TCN_SELCHANGE;
    SendMessage(hMainWnd, WM_NOTIFY, nm.idFrom, (LPARAM)&nm);
    bUpdating=FALSE;
  }
}

// Open the file at the given tab index in Windows Explorer (selected)
static void OpenInExplorer(int nIndex)
{
  FRAMEDATA *lpFrame;
  wchar_t *wpFile;

  lpFrame=(FRAMEDATA *)SendMessage(hMainWnd, AKD_FRAMEFIND, FWF_BYTABINDEX, (LPARAM)nIndex);
  if (!lpFrame) return;
  wpFile=(wchar_t *)SendMessage(hMainWnd, AKD_GETFRAMEINFO, FI_FILEW, (LPARAM)lpFrame);
  if (wpFile && wpFile[0])
  {
    wchar_t wszParams[MAX_PATH + 16];
    wsprintfW(wszParams, L"/select,\"%s\"", wpFile);
    ShellExecuteW(NULL, L"open", L"explorer.exe", wszParams, NULL, SW_SHOWNORMAL);
  }
}

static BOOL CALLBACK DockDlgProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
  if (uMsg == WM_INITDIALOG)
  {
    hWndListBox=GetDlgItem(hDlg, IDC_LISTBOX);
    SendMessageW(hWndListBox, CCM_SETUNICODEFORMAT, TRUE, 0);
    return TRUE;
  }
  if (uMsg == AKDLL_REFRESH)
  {
    DoRefresh();
    return TRUE;
  }
  if (uMsg == WM_SIZE)
  {
    RECT rc;
    HWND hClose=GetDlgItem(hDlg, IDC_CLOSE);
    HWND hTitle=GetDlgItem(hDlg, IDC_TITLE);
    HFONT hFont;
    HDC hDC;
    TEXTMETRICW tm;
    int nLineH, nHeaderH, nBtn, nPad;

    GetClientRect(hDlg, &rc);

    // Measure the dialog font's line height
    hFont=(HFONT)SendMessage(hDlg, WM_GETFONT, 0, 0);
    hDC=GetDC(hDlg);
    if (hFont) SelectObject(hDC, hFont);
    GetTextMetricsW(hDC, &tm);
    ReleaseDC(hDlg, hDC);
    nLineH=tm.tmHeight;                 // text line height
    nPad=nLineH / 3 + 2;                // padding around header
    nBtn=nLineH + 4;                    // square close button size
    nHeaderH=nBtn + nPad;               // total header height

    // Close button: square, vertically padded, at left
    if (hClose) MoveWindow(hClose, nPad, nPad / 2, nBtn, nBtn, TRUE);
    // Title: vertically centered next to the button
    if (hTitle) MoveWindow(hTitle, nPad + nBtn + nPad, (nHeaderH - nLineH) / 2,
                           rc.right - (nPad + nBtn + nPad) - nPad, nLineH, TRUE);
    // Listbox fills everything below the header
    if (hWndListBox) MoveWindow(hWndListBox, 0, nHeaderH, rc.right - 4, rc.bottom - nHeaderH, TRUE);

    // Drag region = title area only (button stays clickable)
    if (dkFileList)
    {
      dkFileList->rcDragDrop.left=nPad + nBtn + nPad;
      dkFileList->rcDragDrop.top=0;
      dkFileList->rcDragDrop.right=rc.right;
      dkFileList->rcDragDrop.bottom=nHeaderH - 1;
    }
    return TRUE;
  }
  if (uMsg == WM_CONTEXTMENU)
  {
    if ((HWND)wParam == hWndListBox)
    {
      int x=(short)LOWORD(lParam);
      int y=(short)HIWORD(lParam);
      POINT ptClient;
      DWORD dwItem;
      int nItem;

      ptClient.x=x; ptClient.y=y;
      ScreenToClient(hWndListBox, &ptClient);
      dwItem=(DWORD)SendMessageW(hWndListBox, LB_ITEMFROMPOINT, 0, MAKELPARAM(ptClient.x, ptClient.y));
      if (HIWORD(dwItem) == 0)
      {
        HMENU hMenu;
        int nCmd;
        nItem=LOWORD(dwItem);
        SendMessageW(hWndListBox, LB_SETCURSEL, nItem, 0);

        hMenu=CreatePopupMenu();
        AppendMenuW(hMenu, MF_STRING, IDM_CTX_CLOSE, L"Close Tab");
        AppendMenuW(hMenu, MF_STRING, IDM_CTX_SAVE, L"Save Tab");
        AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hMenu, MF_STRING, IDM_CTX_EXPLORER, L"Open in Explorer");
        nCmd=(int)TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, x, y, 0, hDlg, NULL);
        DestroyMenu(hMenu);

        if (nCmd == IDM_CTX_EXPLORER)
        {
          OpenInExplorer(nItem);
        }
        else if (nCmd == IDM_CTX_SAVE)
        {
          SwitchToTab(nItem);
          SendMessage(hMainWnd, WM_COMMAND, IDM_FILE_SAVE_CMD, 0);
        }
        else if (nCmd == IDM_CTX_CLOSE)
        {
          SwitchToTab(nItem);
          SendMessage(hMainWnd, WM_COMMAND, IDM_WINDOW_FRAMECLOSE_CMD, 0);
        }
      }
    }
    return TRUE;
  }
  if (uMsg == WM_COMMAND)
  {
    if (LOWORD(wParam) == IDC_LISTBOX && HIWORD(wParam) == LBN_SELCHANGE && !bUpdating)
    {
      int nSel=(int)SendMessageW(hWndListBox, LB_GETCURSEL, 0, 0);
      if (nSel != LB_ERR)
        SwitchToTab(nSel);
      return TRUE;
    }
    if (LOWORD(wParam) == IDC_CLOSE || LOWORD(wParam) == IDCANCEL)
    {
      bInitMain=FALSE;
      if (NewMainProcData)
      {
        SendMessage(hMainWnd, AKD_SETMAINPROC, (WPARAM)NULL, (LPARAM)&NewMainProcData);
        NewMainProcData=NULL;
      }
      hWndListBox=NULL;
      if (dkFileList)
      {
        SendMessage(hMainWnd, AKD_DOCK, DK_DELETE, (LPARAM)dkFileList);
        dkFileList=NULL;
      }
      DestroyWindow(hDlg);
      hWndDock=NULL;
      // Re-layout main window to reclaim the dock space
      SendMessage(hMainWnd, AKD_RESIZE, 0, 0);
      SetFocus(hMainWnd);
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
