// OptionsDlg.cpp : implementation file
//

#include "stdafx.h"
#include "TrafficMonitor.h"
#include "OptionsDlg.h"
#include "afxdialogex.h"

IMPLEMENT_DYNAMIC(COptionsDlg, CBaseDialog)

COptionsDlg::COptionsDlg(int, CWnd* pParent /*=NULL*/)
    : CBaseDialog(IDD_OPTIONS_DIALOG, pParent)
{
}

COptionsDlg::~COptionsDlg()
{
}

CString COptionsDlg::GetDialogName() const
{
    return OPTION_DLG_NAME;
}

void COptionsDlg::DoDataExchange(CDataExchange* pDX)
{
    CBaseDialog::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(COptionsDlg, CBaseDialog)
    ON_BN_CLICKED(IDC_SHOW_HIDE_TASKBAR_WINDOW_BUTTON, &COptionsDlg::OnBnClickedRestartTaskbarButton)
END_MESSAGE_MAP()

BOOL COptionsDlg::OnInitDialog()
{
    SetRememberDlgSize(false);
    CBaseDialog::OnInitDialog();
    SetIcon(theApp.GetMenuIcon(IDI_SETTINGS), FALSE);
    CheckDlgButton(IDC_AUTO_RUN_CHECK, theApp.IsAutoStartEnabled() ? BST_CHECKED : BST_UNCHECKED);
    m_cards = theApp.GetPerformanceSnapshot().gpus;
    const bool choose = m_cards.size() > 2;
    const auto showCard = [&](size_t row, int caption, int name, int picker) {
        auto* combo = static_cast<CComboBox*>(GetDlgItem(picker));
        combo->ShowWindow(choose ? SW_SHOW : SW_HIDE);
        GetDlgItem(name)->ShowWindow(choose ? SW_HIDE : SW_SHOW);
        if (choose)
        {
            for (size_t i = 0; i < m_cards.size(); ++i)
            {
                const auto item = std::to_wstring(i + 1) + L". " + m_cards[i].name;
                combo->AddString(item.c_str());
            }
            combo->SetCurSel(static_cast<int>(row));
        }
        else if (row < m_cards.size())
        {
            SetDlgItemText(caption, m_cards.size() == 1 ? L"GPU" : m_cards[row].label.c_str());
            SetDlgItemText(name, m_cards[row].name.c_str());
        }
        else
        {
            SetDlgItemText(caption, L"");
            if (row == 0)
                SetDlgItemText(name, L"No GPU information available");
        }
    };
    showCard(0, IDC_GPU_TOP_LABEL, IDC_GPU_TOP_NAME, IDC_GPU_TOP_PICK);
    showCard(1, IDC_GPU_BOTTOM_LABEL, IDC_GPU_BOTTOM_NAME, IDC_GPU_BOTTOM_PICK);
    return TRUE;
}

void COptionsDlg::OnOK()
{
    if (m_cards.size() > 2)
    {
        const auto top = static_cast<CComboBox*>(GetDlgItem(IDC_GPU_TOP_PICK))->GetCurSel();
        const auto bottom = static_cast<CComboBox*>(GetDlgItem(IDC_GPU_BOTTOM_PICK))->GetCurSel();
        if (top == CB_ERR || bottom == CB_ERR || top == bottom)
        {
            AfxMessageBox(L"Choose two different GPUs.", MB_OK | MB_ICONWARNING);
            return;
        }
        if ((top != 0 || bottom != 1) && !theApp.SetGpuSelection({m_cards[top].key, m_cards[bottom].key}))
        {
            AfxMessageBox(L"Unable to save the GPU selection.", MB_OK | MB_ICONWARNING);
            return;
        }
    }
    const bool auto_start_enabled = (IsDlgButtonChecked(IDC_AUTO_RUN_CHECK) == BST_CHECKED);
    const bool auto_run_registered = theApp.GetAutoRun(nullptr);
    const bool update_needed = (auto_start_enabled != theApp.IsAutoStartEnabled())
        || (auto_start_enabled && !auto_run_registered)
        || (!auto_start_enabled && auto_run_registered);

    if (update_needed && !theApp.SetAutoStartEnabled(auto_start_enabled))
    {
        AfxMessageBox(_T("Unable to update automatic startup."), MB_OK | MB_ICONWARNING);
        return;
    }

    CBaseDialog::OnOK();
}

void COptionsDlg::OnBnClickedRestartTaskbarButton()
{
    if (theApp.m_pMainWnd != nullptr)
        ::PostMessage(theApp.m_pMainWnd->GetSafeHwnd(), WM_COMMAND, ID_SHOW_TASK_BAR_WND, 0);
}