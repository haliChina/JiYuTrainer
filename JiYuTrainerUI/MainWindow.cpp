#include "stdafx.h"
#include "MainWindow.h"
#include "UpdaterWindow.h"
#include "ConfigWindow.h"
#include "AttackWindow.h"
#include "resource.h"
#include "../JiYuTrainer/JiYuTrainer.h"
#include "../JiYuTrainer/AppPublic.h"
#include "../JiYuTrainer/StringHlp.h"
#include "../JiYuTrainer/StringSplit.h"
#include "../JiYuTrainer/KernelUtils.h"
#include "../JiYuTrainer/DriverLoader.h"
#include "../JiYuTrainer/SysHlp.h"
#include "../JiYuTrainer/MD5Utils.h"
#include "../JiYuTrainer/PathHelper.h"
#include "../JiYuTrainer/EduProducts.h"
#include "../JiYuTrainerUpdater/JiYuTrainerUpdater.h"

using namespace std;

#define TIMER_AOP 2
#define TIMER_RB_DELAY 3
#define TIMER_HIDE_DELAY 4
#define TIMER_AUTO_SHUT 5
#define TIMER_UI_PREVIEW 6

extern JTApp* currentApp;
Logger * currentLogger;

HWND hWndMain = NULL;
int screenWidth, screenHeight;

MainWindow::MainWindow()
{
	currentLogger = currentApp->GetLogger();

	asset_add_ref();
	swprintf_s(wndClassName, MAIN_WND_CLS_NAME);

	if (!initClass()) return;

	screenWidth = GetSystemMetrics(SM_CXSCREEN);
	screenHeight = GetSystemMetrics(SM_CYSCREEN);

	hWndMain = CreateWindow(wndClassName, MAIN_WND_NAME, WS_POPUP, 0, 0, 430, 520, NULL, NULL, currentApp->GetInstance(), this);
	if (!hWndMain)
		return;

	_hWnd = hWndMain;

	init();

	if (currentApp->GetAppIsHiddenMode()) 
		ShowWindow(_hWnd, SW_SHOW);
	else 
		ShowWindow(_hWnd, currentApp->GetAppShowCmd());

	UpdateWindow(_hWnd);

	// CI 截图：按 ui-preview-guard 参数打开指定页面
	if (currentApp->GetAppIsUiPreview() && currentApp->GetAppUiPreviewPage()[0] != L'\0')
		SetTimer(_hWnd, TIMER_UI_PREVIEW, 800, NULL);
}
MainWindow::~MainWindow()
{
	fuck();
	_hWnd = nullptr;
}

bool MainWindow::initClass()
{
	WNDCLASSEXW wcex;
	wcex.cbSize = sizeof(WNDCLASSEX);
	wcex.style = CS_HREDRAW | CS_VREDRAW;
	wcex.lpfnWndProc = wndProc;
	wcex.cbClsExtra = 0;
	wcex.cbWndExtra = 0;
	wcex.hInstance = currentApp->GetInstance();
	wcex.hIcon = LoadIcon(currentApp->GetInstance(), MAKEINTRESOURCE(IDI_APP));
	wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
	wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wcex.lpszMenuName = 0;//MAKEINTRESOURCE(IDC_PLAINWIN);
	wcex.lpszClassName = wndClassName;
	wcex.hIconSm = LoadIcon(wcex.hInstance, MAKEINTRESOURCE(IDI_APP));

	if (RegisterClassExW(&wcex) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS)
		return TRUE;
	return FALSE;
}
MainWindow* MainWindow::ptr(HWND hwnd)
{
	return reinterpret_cast<MainWindow*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
}
bool MainWindow::init()
{
	SciterSetOption(_hWnd, SCITER_ALPHA_WINDOW, TRUE);
	SetWindowLongPtr(_hWnd, GWLP_USERDATA, LONG_PTR(this));
	setup_callback(); // to receive SC_LOAD_DATA, SC_DATA_LOADED, etc. notification
	attach_dom_event_handler(_hWnd, this); // to receive DOM events

	//Settings
	LoadSettings();

	//Init worker
	currentLogger = currentApp->GetLogger();
	currentLogger->SetLogOutPut(LogOutPutCallback);
	currentLogger->SetLogOutPutCallback(LogCallBack, (LPARAM)this);

	currentWorker = currentApp->GetTrainerWorker();
	currentWorker->SetUpdateInfoCallback(this);

	currentApp->LoadDriver();
	
	BOOL result = FALSE;
	HRSRC hResource = FindResource(currentApp->GetInstance(), MAKEINTRESOURCE(IDR_HTML_MAIN), RT_HTML);
	if (hResource) {
		HGLOBAL hg = LoadResource(currentApp->GetInstance(), hResource);
		if (hg) {
			LPVOID pData = LockResource(hg);
			if (pData)
				result = load_html((LPCBYTE)pData, SizeofResource(currentApp->GetInstance(), hResource));
		}
	}

	return result;
}
sciter::value MainWindow::inspectorIsPresent()
{
	HWND hwnd = FindWindow(WSTR("H-SMILE-FRAME"), WSTR("Sciter's Inspector"));
	return sciter::value(hwnd != NULL);
}
sciter::value MainWindow::docunmentComplete()
{
	sciter::dom::element root = get_root();

	body = root.find_first("body");

	status_jiyu_pid = root.get_element_by_id(L"status_jiyu_pid");
	status_jiyu_path = root.get_element_by_id(L"status_jiyu_path");

	extend_area = root.get_element_by_id(L"extend_area");

	status_icon = root.get_element_by_id(L"status_icon");
	status_text_main = root.get_element_by_id(L"status_text_main");
	status_text_more = root.get_element_by_id(L"status_text_more");
	btn_kill = root.get_element_by_id(L"btn_kill");
	btn_top = root.get_element_by_id(L"btn_top");
	btn_restart = root.get_element_by_id(L"btn_restart");
	wnd = root.get_element_by_id(L"wnd");
	status_area = root.get_element_by_id(L"status_area");
	input_cmd = root.get_element_by_id(L"input_cmd");
	tooltip_top = root.get_element_by_id(L"tooltip_top");
	tooltip_fast = root.get_element_by_id(L"tooltip_fast"); 
	btn_protect_stat = root.get_element_by_id(L"btn_protect_stat");
	status_protect = root.get_element_by_id(L"status_protect");
	
	check_band_op = root.get_element_by_id(L"check_band_op");
	check_probit_close_window = root.get_element_by_id(L"check_probit_close_window");
	check_probit_terminate_process = root.get_element_by_id(L"check_probit_terminate_process");
	check_allow_op = root.get_element_by_id(L"check_allow_op");
	check_allow_top = root.get_element_by_id(L"check_allow_top");
	check_auto_update = root.get_element_by_id(L"check_auto_update");
	check_allow_control = root.get_element_by_id(L"check_allow_control");
	check_allow_monitor = root.get_element_by_id(L"check_allow_monitor");
	check_block_keyboard_lock = root.get_element_by_id(L"check_block_keyboard_lock");
	check_fake_screen = root.get_element_by_id(L"check_fake_screen");
	link_choose_fake_screen = root.get_element_by_id(L"link_choose_fake_screen");
	link_clear_fake_screen = root.get_element_by_id(L"link_clear_fake_screen");
	link_windowed_size = root.get_element_by_id(L"link_windowed_size");
	link_dxgi_rewrite = root.get_element_by_id(L"link_dxgi_rewrite");
	text_fakescreen_path = root.get_element_by_id(L"text_fakescreen_path");
	text_fakescreen_status = root.get_element_by_id(L"text_fakescreen_status");
	link_refresh_edu_products = root.get_element_by_id(L"link_refresh_edu_products");
	edu_product_list = root.get_element_by_id(L"edu_product_list");
	repair_message = root.get_element_by_id(L"repair_message");
	repair_list = root.get_element_by_id(L"repair_list");
	repair_status = root.get_element_by_id(L"repair_status");
	link_read_jiyu_password2 = root.get_element_by_id(L"link_read_jiyu_password2");
	link_unload_netfilter = root.get_element_by_id(L"link_unload_netfilter");

	cmds_message = root.get_element_by_id(L"cmds_message");
	common_message = root.get_element_by_id(L"common_message");
	common_message_title = root.get_element_by_id(L"common_message_title");
	common_message_text = root.get_element_by_id(L"common_message_text");
	update_message_newver = root.get_element_by_id(L"update_message_newver");
	update_message_text = root.get_element_by_id(L"update_message_text");
	update_message = root.get_element_by_id(L"update_message");
	isnew_message = root.get_element_by_id(L"isnew_message");
	isnew_message_text = root.get_element_by_id(L"isnew_message_text");
	isnew_message_title = root.get_element_by_id(L"isnew_message_title");

	domComplete = true;

	//Appily settings to ui
	LoadSettingsToUi();
	WritePendingLogs();
	UpdateEduProductList();

	return sciter::value(domComplete);
}
sciter::value MainWindow::exitClick()
{
	SendMessage(_hWnd, WM_SYSCOMMAND, SC_CLOSE, NULL);
	return sciter::value::null();
}
sciter::value MainWindow::toGithub() {
	SysHlp::OpenUrl(L"https://github.com/imengyu/JiYuTrainer");
	return sciter::value::null();
}
sciter::value MainWindow::refreshEduProducts()
{
	UpdateEduProductList();
	return sciter::value::null();
}

// 只读检测当前运行的教室软件：进程名 + 路径特征双命中，不注入、不结束进程。
void MainWindow::UpdateEduProductList()
{
	if (!domComplete) return;

	std::vector<EduDetectedItem> items;
	EduDetectProducts(&items);

	std::wstring html;
	if (items.empty()) {
		html = L"<div class=\"edu-item\"><span class=\"edu-dot muted\"></span>未检测到其他教室软件</div>";
	}
	else {
		for (size_t i = 0; i < items.size(); ++i) {
			WCHAR pidText[32] = { 0 };
			swprintf_s(pidText, L"%lu", (unsigned long)items[i].pid);
			html += L"<div class=\"edu-item\"><span class=\"edu-dot\"></span><b>";
			html += items[i].product;
			html += L"</b>&nbsp;";
			html += items[i].exe;
			html += L"&nbsp;<span class=\"text-muted\">PID ";
			html += pidText;
			html += L"</span></div>";
		}
	}

	LPCSTR utf8 = StringHlp::UnicodeToUtf8(html.c_str());
	if (utf8) {
		edu_product_list.set_html((UCHAR*)utf8, strlen(utf8));
		FreeStringPtr(utf8);
	}
}

void MainWindow::OnWmCommand(WPARAM wParam)
{
	switch (wParam)
	{
	case IDM_SHOWMAIN: {
		if (IsWindowVisible(_hWnd)) {
			//sciter::dom::element root(get_root());
			//root.call_function("closeWindow");
			ShowWindow(_hWnd, SW_HIDE);
		}
		else
		{
			ShowWindow(_hWnd, SW_SHOW);
			SetWindowPos(_hWnd, HWND_TOP, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
		}
		break;
	}
	case IDM_EXIT: {
		if (currentControlled) {
			sciter::dom::element(get_root()).call_function("showExitMessage");
			if (!IsWindowVisible(_hWnd)) SendMessage(_hWnd, WM_COMMAND, IDM_SHOWMAIN, NULL);
		}
		else Close();
		break;
	}
	case IDM_HELP: ShowHelp(); break;
	case IDC_UPDATE_CLOSE: {
		Close();
		break;
	}
	default: break;
	}
}
BOOL MainWindow::OnWmCreate()
{
	return TRUE;
}
void MainWindow::OnWmDestroy()
{
	if (!isUserCancel && currentControlled)
		SysHlp::RunApplicationPriviledge(currentApp->GetFullPath(), L"-r1");

	//Save some settings
	SaveSettingsOnQuit();

	CloseHelp();

	UnregisterHotKey(_hWnd, hotkeyShowHide);
	UnregisterHotKey(_hWnd, hotkeySwFull);

	SetWindowLong(_hWnd, GWL_USERDATA, 0);

	PostQuitMessage(0);

	_hWnd = NULL;
}
void MainWindow::OnWmHotKey(WPARAM wParam)
{
	if (wParam == hotkeyShowHide) {

		if (IsWindowVisible(_hWnd)) {
			if (currentAttackWindow) 
				SendMessage(currentAttackWindow->get_hwnd(), WM_MY_FORCE_HIDE, 0, 0);
			if (currentHelpWindow)
				SendMessage(currentHelpWindow->get_hwnd(), WM_MY_FORCE_HIDE, 0, 0);
		}

		SendMessage(_hWnd, WM_COMMAND, IDM_SHOWMAIN, NULL);
	}
	if (wParam == hotkeySwFull) {
		if(!currentWorker->SwitchFakeFull())
			ShowTrayBaloonTip(L"JiYu Trainer 提示", L"您已退出假装全屏模式");
	}
}
void MainWindow::OnWmTimer(WPARAM wParam)
{
	if (wParam == TIMER_UI_PREVIEW) {
		KillTimer(_hWnd, TIMER_UI_PREVIEW);
		sciter::dom::element(get_root()).call_function("previewOpenPage",
			sciter::value(currentApp->GetAppUiPreviewPage()));
	}
	if (wParam == TIMER_AOP) {
		SetWindowPos(_hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
	}
	if (wParam == TIMER_RB_DELAY) {
		KillTimer(_hWnd, TIMER_RB_DELAY);
		currentLogger->Log(L"Send main path message ");
		currentWorker->RunOperation(TrainerWorkerOp1);
	}
	if (wParam == TIMER_HIDE_DELAY) {
		KillTimer(_hWnd, TIMER_HIDE_DELAY);
		SendMessage(_hWnd, WM_SYSCOMMAND, SC_CLOSE, NULL);
	}
	if (wParam == TIMER_AUTO_SHUT) {
		autoShutSec--;
		if (autoShutSec < 0) {
			currentLogger->LogInfo(L"Achieve shutdown time");
			KillTimer(_hWnd, TIMER_AUTO_SHUT);
			OnRunCmd(L"sss");
		}
	}
}
void MainWindow::OnWmUser(WPARAM wParam, LPARAM lParam)
{
	if (lParam == WM_LBUTTONDBLCLK)
		SendMessage(_hWnd, WM_COMMAND, IDM_SHOWMAIN, lParam);
	if (lParam == WM_RBUTTONDOWN)
	{
		POINT pt;
		GetCursorPos(&pt);//取鼠标坐标  
		SetForegroundWindow(_hWnd);//解决在菜单外单击左键菜单不消失的问题  
		TrackPopupMenu(hMenuTray, TPM_RIGHTBUTTON, pt.x - 177, pt.y, NULL, _hWnd, NULL);//显示菜单并获取选项ID  
	}
}
void MainWindow::OnRunCmd(LPCWSTR cmd)
{
	wstring cmdx(cmd);
	if (cmdx == L"") ShowFastTip(L"<h4>请输入命令！</h4>");
	else {
		bool succ = true;
		vector<wstring> cmds;
		SplitString(cmdx, cmds, L" ");
		int len = cmds.size();
		wstring cmd = (cmds)[0];
		if (cmd == L"killst") {
			if (currentWorker->Kill())
				currentLogger->Log(L"已成功结束极域进程");
		}
		else if (cmd == L"rerunst") {
			if (currentWorker->Rerun())
				currentLogger->Log(L"已成功运行极域进程");
		}
		else if (cmd == L"kill") {
			if (len >= 2) {
				bool force = false;
				if (len >= 3)  force = ((cmds)[2] == L"true");
				currentWorker->KillProcess(_wtoi((cmds)[1].c_str()), force);
			}
			else currentLogger->LogError(L"缺少参数 (pid)");
		}
		else if (cmd == L"findps") {
			if (len >= 2) {
				DWORD pid = 0;
				LPCWSTR procName = (cmds)[1].c_str();
				if (currentWorker->FindProcess(procName, &pid)) currentLogger->LogError(L"进程名为：%s 的第一个进程PID 为：%d", procName, pid);
				else currentLogger->LogError(L"未找到进程：%s", procName);
			}
			else currentLogger->LogError(L"缺少参数 (pid)");
		}
		else if (cmd == L"ss") { 
			currentWorker->RunOperation(TrainerWorkerOpVirusBoom);
			currentLogger->Log(L"已发送 ss 命令"); 
		}
		else if (cmd == L"sss") {
			currentWorker->RunOperation(TrainerWorkerOpVirusQuit);
			ExitWindowsEx(EWX_SHUTDOWN | EWX_FORCE, 0);
			SendMessage(_hWnd, WM_COMMAND, IDM_EXIT, NULL);
		}
		else if (cmd == L"ssr") {
			currentWorker->RunOperation(TrainerWorkerOpVirusQuit);
			ExitWindowsEx(EWX_REBOOT | EWX_FORCE, 0); 
			SendMessage(_hWnd, WM_COMMAND, IDM_EXIT, NULL);
		}
		else if (cmd == L"sst") {
			if (len >= 2) {
				LPCWSTR str = (cmds)[1].c_str();
				if (StrEqual(str, L"-c")) {
					KillTimer(_hWnd, TIMER_AUTO_SHUT);
					autoShutSec = 0;
					currentLogger->Log(L"关机已取消");
				}
				else {
					autoShutSec = _wtoi(str);
					SetTimer(_hWnd, TIMER_AUTO_SHUT, 1000, NULL);
					currentLogger->Log(L"预定将在 %d 秒后关机，输入 sst -c 取消关机", autoShutSec);
				}
			}
			else {
				currentLogger->Log(L"预定将在 %d 秒后关机，输入 sst -c 取消关机", autoShutSec);
			}
		}
		else if (cmd == L"ssss") currentApp->RunOperation(AppOperationKShutdown);
		else if (cmd == L"sssr") currentApp->RunOperation(AppOperationKReboot);
		else if (cmd == L"ckend") { 
			currentWorker->RunOperation(TrainerWorkerOpVirusQuit); 
			currentLogger->Log(L"已与极域分离");
		}
		else if (cmd == L"unloaddrv") {
			currentApp->RunOperation(AppOperationUnLoadDriver);
		}
		else if (cmd == L"floaddrv") {
			currentApp->RunOperation(AppOperationForceLoadDriver);
		}
		else if (cmd == L"fuljydrv") {
			currentWorker->RunOperation(TrainerWorkerOp4);
			currentLogger->LogWarn2(L"此操作过于危险，已经弃用");
		}
		else if (cmd == L"inspector") sciter::dom::element(get_root()).call_function("runInspector");
		else if (cmd == L"whereisi") {
			currentLogger->Log(L"本程序路径是：%s", currentApp->GetFullPath());
		}
		else if (cmd == L"testupdate") {
			UpdaterWindow u(_hWnd);
			u.RunLoop();
		}	
		else if (cmd == L"jypasswd") { 
			LPCWSTR passwd;
			int res = MessageBox(_hWnd, L"您是否希望使用解密模式读取极域密码？\n选择 [是]  使用解密模式读取极域密码，适用于极域6.0版本\n选择 [否]  则直接读取极域注册表密码，适用于极域老版本", L"JiYuTrainer - 提示", MB_ICONASTERISK | MB_YESNOCANCEL);
			if (res == IDYES) passwd = (LPCWSTR)currentWorker->RunOperation(TrainerWorkerOp3);
			else if (res == IDNO) passwd = (LPCWSTR)currentWorker->RunOperation(TrainerWorkerOp2);
			else return;
			if (passwd) {
				if (StrEmepty(passwd)) {
					MessageBox(_hWnd, L"已成功读取极域密码，密码为空。", L"JiYuTrainer - 提示", MB_ICONINFORMATION);
				}
				else {
					FAST_STR_BINDER(str, L"已成功读取极域密码，\n密码是：%s", 128, passwd);
					MessageBox(_hWnd, str, L"JiYuTrainer - 提示", MB_ICONINFORMATION);
				}
			}
			else MessageBox(_hWnd, L"极域电子教室密码读取失败！或许你可以用 mythware_super_password 试试", L"JiYuTrainer - 提示", MB_ICONEXCLAMATION);
		}
		else if (cmd == L"attack") {
			if (currentAttackWindow == nullptr)
				currentAttackWindow = new AttackWindow(_hWnd);
			else
				currentAttackWindow->Show();
		}
		else if (cmd == L"unload_netfilter") {
			if (MessageBox(_hWnd, L"您是否希望解除极域的网络控制？此操作会卸载极域的网络过滤驱动，卸载以后网络将不受其控制。\n" 
				"卸载过程中可能卡顿，请等待程序执行完成。\n此操作只需执行一次即可。\n提示：在卸载完成以后最好在“控制面板”>"
				"“网络和共享中心”>“更改适配器选项”，选本地连接，右键禁用再启用，这样可以重启网络使设置生效。", L"JiYuTrainer - 提示", MB_ICONWARNING | MB_YESNO) == IDYES)
				if (currentWorker->RunOperation(TrainerWorkerOp5))
					MessageBox(_hWnd, L"卸载极域的网络过滤驱动成功", L"JiYuTrainer - 提示", MB_ICONINFORMATION);
		}
		else if (cmd == L"uj") {
			if (currentWorker) {
				//卸载病毒
				currentWorker->RunOperation(TrainerWorkerOpVirusBoom);
				currentWorker->RunOperation(TrainerWorkerOpForceUnLoadVirus);
			}
		}
#if _DEBUG
		else if (cmd == L"test") currentLogger->Log(L"测试命令，无功能");
		else if (cmd == L"test2") currentWorker->SendMessageToVirus(L"test2:f");
		else if (cmd == L"test3") MessageBox(hWndMain, L"MessageBox", L"test3", 0);
		else if (cmd == L"test5") {
			ShowUpdateMessage(L"您的 JiYu Trainer 是最新版本", L"您的 JiYu Trainer 是最新的版本! 时常更新是个好习惯，可以给你带来更好的软件使用体验");
		}
		else if (cmd == L"test6") {
			ShowUpdateMessage(L"更新失败", L"检查更新失败，请检查您的网络连接？");
		}
		else if (cmd == L"test7") {
			ShowUpdateMessage(L"更新服务器返回了错误的结果", L"(⊙o⊙)？糟糕，更新服务器出了一点故障，请你稍后再试");
		}
#endif
		else if (cmd == L"version") {
			currentLogger->Log(L"当前版本是：%hs", CURRENT_VERSION);
		}
		else if (cmd == L"config") {
			ShowMoreSettings(_hWnd);
		}
		else if (cmd == L"crash") {
			currentLogger->Log(L"测试崩溃功能");
			currentApp->RunOperation(AppOperation3);
		}
		else if (cmd == L"exit" || cmd == L"quit") {
			currentWorker->RunOperation(TrainerWorkerOpVirusQuit);
			SendMessage(hWndMain, WM_COMMAND, IDM_EXIT, NULL);
		}
		else if (cmd == L"hide") { ShowWindow(hWndMain, SW_HIDE); }
		else {
			succ = false;
			ShowFastMessage(L"未知命令", L"要查看所有命令及使用方法，请在源代码中查看。");
		}
		if (succ) input_cmd.set_value(sciter::value(L""));
	}
}
void MainWindow::OnFirstShow()
{
	//热键
	hotkeyShowHide = GlobalAddAtom(L"HotKeyShowHide");
	hotkeySwFull = GlobalAddAtom(L"HotKeySwFull");

	int setHotKeyFakeFull = currentApp->GetSettings()->GetSettingInt(L"HotKeyFakeFull", 1606);
	int setHotKeyShowHide = currentApp->GetSettings()->GetSettingInt(L"HotKeyShowHide", 1604);

	UINT mod = 0, vk = 0;
	SysHlp::HotKeyCtlToKeyCode(setHotKeyShowHide, &mod, &vk);
	if (!RegisterHotKey(_hWnd, hotkeyShowHide, mod, vk))
		currentLogger->LogWarn(L"热键 快速显示/隐藏窗口 注册失败，请检查是否有程序占用，错误：%d", GetLastError());

	SysHlp::HotKeyCtlToKeyCode(setHotKeyFakeFull, &mod, &vk);
	if (!RegisterHotKey(_hWnd, hotkeySwFull, mod, vk))
		currentLogger->LogWarn(L"热键 紧急全屏 注册失败，请检查是否有程序占用，错误：%d", GetLastError());

	//托盘图标
	WM_TASKBARCREATED = RegisterWindowMessage(TEXT("TaskbarCreated"));
	CreateTrayIcon(_hWnd);
	hMenuTray = LoadMenu(currentApp->GetInstance(), MAKEINTRESOURCE(IDR_MAINMENU));
	hMenuTray = GetSubMenu(hMenuTray, 0);

	HBITMAP hIconExit = LoadBitmap(currentApp->GetInstance(), MAKEINTRESOURCE(IDB_CLOSE));
	HBITMAP hIconHelp = LoadBitmap(currentApp->GetInstance(), MAKEINTRESOURCE(IDB_HELP));

	SetMenuItemBitmaps(hMenuTray, IDM_EXIT, MF_BITMAP, hIconExit, hIconExit);
	SetMenuItemBitmaps(hMenuTray, IDM_HELP, MF_BITMAP, hIconHelp, hIconHelp);

	//初始化控制器
	currentWorker->Init();
	currentWorker->Start();

	//显示重启提示
	if (currentApp->IsCommandExists(L"r1")) {
		currentLogger->LogInfo(L"Reboot mode 1");
		ShowFastMessage(L"刚才进程意外退出", L"极域可能试图结束本进程，或是其他软件（比如任务管理器）结束了本进程，为了安全，我们已经重启了软件进程，您如果要退出本软件的话，请手动点击托盘图标>退出软件。");
	}
	else if (currentApp->IsCommandExists(L"r2")) {
		currentLogger->LogInfo(L"Reboot mode 2");
		ShowFastTip(L"刚才意外与病毒失去联系，现已杀死极域并重启软件主进程");
	}
	else if (currentApp->IsCommandExists(L"r3")) {
		currentLogger->LogInfo(L"Reboot mode 3");
		ShowFastTip(L"软件已重启");
	}

	if (currentApp->IsCommandExists(L"ia")) {
		ShowFastMessage(L"更新完成！", L"您已经更新到软件最新版本，我们努力保证您的最佳使用体验，时常更新是非常好的做法。");
	}

	//运行更新
	if (setAutoUpdate)
		CreateThread(NULL, NULL, (LPTHREAD_START_ROUTINE)UpdateThread, this, 0, NULL);

	currentLogger->LogInfo(L"控制器已启动");

	if (currentApp->GetAppIsHiddenMode()) {
		hideTipShowed = true;
		SetTimer(_hWnd, TIMER_HIDE_DELAY, 400, NULL);
	}
}

bool MainWindow::on_event(HELEMENT he, HELEMENT target, BEHAVIOR_EVENTS type, UINT_PTR reason)
{
	sciter::dom::element ele(he);
	if (type == HYPERLINK_CLICK)
	{
		if (ele.get_attribute("id") == L"btn_about" || ele.get_attribute("id") == L"link_help") ShowHelp();
		else if (ele.get_attribute("id") == L"btn_top") {
			if (setTopMost) {
				setTopMost = false;
				btn_top.set_attribute("class", L"btn-footers btn-top ml-0");
				tooltip_top.set_text(L"本窗口置顶");
				KillTimer(_hWnd, TIMER_AOP);
				SetWindowPos(hWndMain, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
			}
			else {
				setTopMost = true;
				btn_top.set_attribute("class", L"btn-footers btn-top ml-0 topmost");
				tooltip_top.set_text(L"取消置顶");
				SetTimer(_hWnd, TIMER_AOP, 400, NULL);
				SetWindowPos(hWndMain, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
			}
		}
		else if (ele.get_attribute("id") == L"btn_kill") {
			if (currentWorker->Kill())
				ShowFastTip(L"<h4>已成功结束极域电子教室</h4>");
		}
		else if (ele.get_attribute("id") == L"btn_restart") {
			if (currentWorker->Rerun())
				ShowFastTip(L"<h4>已启动极域电子教室</h4>");
		}
		else if (ele.get_attribute("id") == L"link_save_setting") {
			SaveSettings();
			ShowFastTip(L"<h4>设置保存成功！</h4>");
		}
		else if (ele.get_attribute("id") == L"link_setto_default") {
			ResetSettings();
			ShowFastTip(L"<h4>已恢复默认设置</h4>");
		}
		else if (ele.get_attribute("id") == L"link_checkupdate") {
			ShowFastTip(L"正在检查更新... ");
			if (JUpdater_CheckInternet()) {
				int updateStatus = JUpdater_CheckUpdate(true);
				CloseFastTip();
				if (updateStatus == UPDATE_STATUS_LATEST)  ShowUpdateMessage(L"您的 JiYu Trainer 是最新版本", L"您的 JiYu Trainer 是最新的版本！时常更新是个好习惯，可以给你带来更好的软件使用体验");
				else if (updateStatus == UPDATE_STATUS_HAS_UPDATE) GetUpdateInfo();
				else if (updateStatus == UPDATE_STATUS_COULD_NOT_CONNECT) ShowUpdateMessage(L"更新失败",  L"检查更新失败，请检查您的网络连接？");
				else if (updateStatus == UPDATE_STATUS_NOT_SUPPORT) ShowUpdateMessage(L"更新服务器返回了错误的结果", L"(⊙o⊙)？糟糕，更新服务器出了一点故障，请你稍后再试");
			}
			else ShowFastTip(L"检查更新失败，请检查您的网络连接？");
		}
		else if (ele.get_attribute("id") == L"link_runcmd") {
			sciter::value cmdsx(input_cmd.get_value());
			OnRunCmd(cmdsx.to_string().c_str());
		}
		else if (ele.get_attribute("id") == L"link_open_attack") {
			// 局域网指令测试（UDP）：发送的是真实数据包，先弹一次风险确认。
			if (MessageBox(_hWnd, L"该工具会向局域网内目标主机发送真实 UDP 数据包（发送消息 / 执行命令 / 关机 / 重启）。\n"
				L"仅在你拥有、管理或已获得明确授权的实验设备与网络上使用；不要用于影响他人设备或扰乱教学秩序，后果由使用者自行承担。\n\n是否继续打开？",
				L"JiYuTrainer - 风险提示", MB_ICONWARNING | MB_YESNO) == IDYES) {
				if (currentAttackWindow == nullptr)
					currentAttackWindow = new AttackWindow(_hWnd);
				else
					currentAttackWindow->Show();
			}
		}
		else if (ele.get_attribute("id") == L"link_exit") SendMessage(_hWnd, WM_COMMAND, IDM_EXIT, NULL);
		else if (ele.get_attribute("id") == L"update_message_update") {
			UpdaterWindow updateWindow(_hWnd);
			updateWindow.RunLoop();
		}
		else if (ele.get_attribute("id") == L"exit_message_kill_and_exit") {
			isUserCancel = true;
			currentWorker->Kill(true);
			Close();
		}
		else if (ele.get_attribute("id") == L"exit_message_end_ctl_and_exit") {
			isUserCancel = true;
			currentWorker->RunOperation(TrainerWorkerOpVirusQuit);
			Close();
		}
		else if (ele.get_attribute("id") == L"link_uninstall") {
			if (MessageBox(_hWnd, L"你是否真的要卸载本软件？\n卸载会删除本软件相关安装文件，但不会删除源安装包；并且卸载过程中会暂时结束极域主进程，稍后您需要手动启动极域。", L"JiYuTrainer - 警告", MB_YESNO | MB_ICONEXCLAMATION) == IDYES)
				currentApp->UnInstall();
		}
		else if (ele.get_attribute("id") == L"link_read_jiyu_password" || ele.get_attribute("id") == L"link_read_jiyu_password2") { OnRunCmd(L"jypasswd"); CloseCmdsTip(); }
		else if (ele.get_attribute("id") == L"link_unload_netfilter") { OnRunCmd(L"unload_netfilter"); CloseCmdsTip(); }
		else if (ele.get_attribute("id") == L"link_hide") { OnRunCmd(L"hide"); }
		else if (ele.get_attribute("id") == L"link_shutdown") {
			if (MessageBox(_hWnd, L"你是否真的要关闭电脑？", L"JiYuTrainer - 警告", MB_YESNO | MB_ICONEXCLAMATION) == IDYES) 
				OnRunCmd(L"sss");
		}
		else if (ele.get_attribute("id") == L"link_reboot") {
			if (MessageBox(_hWnd, L"你是否真的要重启电脑？", L"JiYuTrainer - 警告", MB_YESNO | MB_ICONEXCLAMATION) == IDYES) 
				OnRunCmd(L"ssr");
		}
		else if (ele.get_attribute("id") == L"link_save_guard_setting") {
			SaveSettings();
			ShowFastTip(L"<h4>设置保存成功！</h4>");
		}
		else if (ele.get_attribute("id") == L"link_guard_setto_default") {
			ResetSettings();
			ShowFastTip(L"<h4>已恢复默认设置</h4>");
		}
		else if (ele.get_attribute("id") == L"link_choose_fake_screen") {
			TCHAR strFilename[MAX_PATH] = { 0 };
			if (SysHlp::ChooseFileSingal(_hWnd, NULL, L"请选择用于替换屏幕截图的图片", L"图片文件(*.png;*.jpg;*.jpeg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0所有文件(*.*)\0*.*\0\0\0",
				strFilename, NULL, strFilename, MAX_PATH)) {
				setFakeScreenImage = strFilename;
				setFakeScreenEnabled = true;
				UpdateFakeScreenUi();
			}
		}
		else if (ele.get_attribute("id") == L"link_clear_fake_screen") {
			setFakeScreenImage = L"";
			setFakeScreenEnabled = false;
			UpdateFakeScreenUi();
		}
		else if (ele.get_attribute("id") == L"link_windowed_size") {
			setWindowedPercent += 10;
			if (setWindowedPercent > 90) setWindowedPercent = 50;
			UpdateWindowedSizeUi();
		}
		else if (ele.get_attribute("id") == L"link_dxgi_rewrite") {
			setDxgiRewrite = (setDxgiRewrite + 1) % 3;
			UpdateDxgiRewriteUi();
		}
		else if (ele.get_attribute("id") == L"link_refresh_edu_products") {
			UpdateEduProductList();
		}
		else if (ele.get_attribute("id") == L"link_system_repair") ShowRepairPanel();
		else if (ele.get_attribute("id") == L"link_repair_all" || ele.get_attribute("id") == L"link_repair_all2") RunRepairAll();
		else if (ele.get_attribute("id") == L"link_more_settings") ShowMoreSettings(_hWnd);
		else if (ele.get_attribute("id") == L"link_locate_jiyu_position") {
			TCHAR strFilename[MAX_PATH] = { 0 };
			if (SysHlp::ChooseFileSingal(_hWnd, NULL, L"请选择极域主进程 StudentMain.exe 的位置", L"StudentMain.exe\0*.exe\0所有文件(*.*)\0*.*\0\0\0",
				strFilename, NULL, strFilename, MAX_PATH)) {		
				if (currentWorker->AppointStudentMainLocation(strFilename)) ShowFastTip(L"已更改极域主进程位置");
				else MessageBox(hWndMain, L"您选择的主进程位置无效。", L"JiYuTrainer - 提示", MB_ICONEXCLAMATION);
			}
		}
		else {
			std::wstring id = ele.get_attribute("id").c_str();
			if (id.compare(0, 12, L"repair_item_") == 0) RunRepairOne(_wtoi(id.c_str() + 12));
			else if (id.compare(0, 12, L"repair_tool_") == 0) OpenRepairTool(_wtoi(id.c_str() + 12));
		}
	}
	else if (type == BUTTON_CLICK)
	{
		if (ele.get_attribute("id") == L"check_ck") {
			if (currentWorker->Running()) {
				ele.set_value(sciter::value(false));
				currentWorker->Stop();
				currentLogger->LogInfo(L"控制器已停止");
			}
			else {
				currentWorker->Start();
				ele.set_value(sciter::value(true));
				currentLogger->LogInfo(L"控制器正在运行");
			}
		}
	}
	return false;
}

void MainWindow::OnUpdateStudentMainInfo(bool running, LPCWSTR fullPath, DWORD pid, bool byuser)
{
	if (!domComplete) 
		return;

	if (running) {
		btn_kill.set_attribute("style", L"");
		btn_restart.set_attribute("style", L"display: none;");

		WCHAR w[16]; swprintf_s(w, L"%d", pid);
		status_jiyu_pid.set_text(w);
	}
	else {
		btn_restart.set_attribute("style", L"");
		btn_kill.set_attribute("style", L"display: none;");
	}

	if (StringHlp::StrEmeptyW(fullPath)) {
		link_read_jiyu_password2.set_attribute("style", L"display: none;");
		status_jiyu_path.set_text(L"未找到极域电子教室");
	}
	else {
		link_read_jiyu_password2.set_attribute("style", L"");
		std::wstring s1(fullPath);
		s1 += L"<br/><small>点击运行极域电子教室</small>";
		LPCSTR textMore2 = StringHlp::UnicodeToUtf8(s1.c_str());
		status_jiyu_path.set_html((UCHAR*)textMore2, strlen(textMore2));
		FreeStringPtr(textMore2);
	}
}
void MainWindow::OnUpdateState(TrainerStatus status, LPCWSTR textMain, LPCWSTR textMore)
{
	if (!domComplete) return;

	currentStatus = status;
	currentControlled = (currentStatus == TrainerStatus::TrainerStatusControlled || currentStatus == TrainerStatus::TrainerStatusControlledAndUnLocked);

	status_text_main.set_text(textMain);
	LPCSTR textMore2 = StringHlp::UnicodeToUtf8(textMore);
	status_text_more.set_html((UCHAR*)textMore2, strlen(textMore2));
	FreeStringPtr(textMore2);

	int protectStat = 0;

	switch (status)
	{
	case TrainerWorkerCallback::TrainerStatusNotFound: status_icon.set_attribute("class", L"state-not-found"); wnd.set_attribute("class", L"window-box state-notwork"); protectStat = 0;  break;
	case TrainerWorkerCallback::TrainerStatusNotRunning: status_icon.set_attribute("class", L"state-not-run"); wnd.set_attribute("class", L"window-box state-notwork");  protectStat = 0; break;
	case TrainerWorkerCallback::TrainerStatusUnknowProblem: status_icon.set_attribute("class", L"state-unknow-problem"); wnd.set_attribute("class", L"window-box state-warn");  protectStat = 1;  break;
	case TrainerWorkerCallback::TrainerStatusControllFailed: status_icon.set_attribute("class", L"state-failed"); wnd.set_attribute("class", L"window-box state-warn");  protectStat = 1; break;
	case TrainerWorkerCallback::TrainerStatusControlled: status_icon.set_attribute("class", L"state-ctl-no-lock"); wnd.set_attribute("class", L"window-box state-work");  protectStat = 2;  break;
	case TrainerWorkerCallback::TrainerStatusControlledAndUnLocked: status_icon.set_attribute("class", L"state-ctl-unlock"); wnd.set_attribute("class", L"window-box state-work"); protectStat = 2;  break;
	case TrainerWorkerCallback::TrainerStatusStopped: status_icon.set_attribute("class", L"state-manual-stop"); wnd.set_attribute("class", L"window-box state-warn");  protectStat = 1; break;
	default:
		break;
	}
	
	if (protectStat == 0) {
		btn_protect_stat.set_attribute("class", L"btn-footers protect-stat no-danger");
		status_protect.set_text(L"您未受到极域电子教室的控制");
	}
	else if (protectStat == 1) {
		btn_protect_stat.set_attribute("class", L"btn-footers protect-stat not-protected");
		status_protect.set_text(L"出现错误，无法保护您免受极域电子教室的控制");
	}
	else if (protectStat == 2) {
		btn_protect_stat.set_attribute("class", L"btn-footers protect-stat protected");
		status_protect.set_text(L"已保护您免受极域电子教室的控制");
	}
}
void MainWindow::OnResolveBlackScreenWindow()
{
	if (!domComplete) return;
	ShowFastTip(L"<h5>已关闭极域的黑屏窗口，您可以继续您的工作了！</h5>");
}
void MainWindow::OnBeforeSendStartConf()
{
	SetTimer(_hWnd, TIMER_RB_DELAY, 1500, NULL);
}
void MainWindow::OnSimpleMessageCallback(LPCWSTR text)
{
	if (!domComplete) return;
	ShowFastTip(text);
}
void MainWindow::OnAllowGbTop() {
	setAllowGbTop = true;
	LoadSettingsToUi();
	SaveSettings();
}
void MainWindow::OnShowHelp()
{
	ShowHelp();
}

void MainWindow::ShowHelp()
{
	if (currentHelpWindow == nullptr)
		currentHelpWindow = new	HelpWindow(_hWnd);
	else
		currentHelpWindow->Show();
}
void MainWindow::CloseHelp()
{
	if (currentHelpWindow != nullptr) {
		currentHelpWindow->Close();
		delete currentHelpWindow;
		currentHelpWindow = nullptr;
	}
}

void MainWindow::ShowFastTip(LPCWSTR text) 
{
	LPCSTR textMore2 = StringHlp::UnicodeToUtf8(text);
	tooltip_fast.set_html((UCHAR*)textMore2, strlen(textMore2));
	FreeStringPtr(textMore2);
	sciter::dom::element(get_root()).call_function("showFastTip");
}
void MainWindow::CloseFastTip()
{
	sciter::dom::element(get_root()).call_function("closeFastTip");
}
void MainWindow::ShowUpdateMessage(LPCWSTR title, LPCWSTR text)
{
	isnew_message_title.set_text(title);
	LPCSTR textMore2 = StringHlp::UnicodeToUtf8(text);
	isnew_message_text.set_html((UCHAR*)textMore2, strlen(textMore2));
	FreeStringPtr(textMore2);
	isnew_message.set_attribute("class", L"window-extend-area upper with-mask shown");
}
void MainWindow::ShowFastMessage(LPCWSTR title, LPCWSTR text)
{
	common_message_title.set_text(title);
	common_message_text.set_text(text);
	common_message.set_attribute("class", L"window-extend-area upper with-mask shown");
}
void MainWindow::CloseCmdsTip() {
	sciter::dom::element root(get_root());
	root.call_function("close_cmds_tip");
}
void MainWindow::GetUpdateInfo() {
	CHAR newUpdateMessage[256];
	if (JUpdater_GetUpdateNew(newUpdateMessage, 256))
		update_message_text.set_html((UCHAR*)newUpdateMessage, strlen(newUpdateMessage));
	update_message_newver.set_text(JUpdater_GetUpdateNewVer());
	update_message.set_attribute("class", L"window-extend-area upper with-mask shown");
}

void MainWindow::LoadSettings()
{
	SettingHlp *settings = currentApp->GetSettings();
	setTopMost = settings->GetSettingBool(L"TopMost", false);
	setAutoUpdate = settings->GetSettingBool(L"AutoUpdate ", true);
	setAutoIncludeFullWindow = settings->GetSettingBool(L"AutoIncludeFullWindow", false);
	setAllowAllRunOp = settings->GetSettingBool(L"AllowAllRunOp", true);
	setAutoForceKill = settings->GetSettingBool(L"AutoForceKill", false);
	setAllowMonitor = settings->GetSettingBool(L"AllowMonitor", true);
	setAllowControl = settings->GetSettingBool(L"AllowControl", false);
	setAllowGbTop = settings->GetSettingBool(L"AllowGbTop", false);
	setProhibitKillProcess = settings->GetSettingBool(L"ProhibitKillProcess", true);
	setProhibitCloseWindow = settings->GetSettingBool(L"ProhibitCloseWindow", true);
	setBandAllRunOp = settings->GetSettingBool(L"BandAllRunOp", false);
	setDoNotShowTrayIcon = settings->GetSettingBool(L"DoNotShowTrayIcon", false);
	
	setCkInterval = settings->GetSettingInt(L"CKInterval", 3100);
	if (setCkInterval < 1000 || setCkInterval > 10000) setCkInterval = 3000;

	// 画面替换 / 键盘锁拦截 / 广播窗口化比例
	setFakeScreenEnabled = settings->GetSettingBool(L"FakeScreenEnabled", false);
	std::wstring fakeImage = settings->GetSettingStr(L"FakeScreenImage", L"", 512);
	setFakeScreenImage = fakeImage.c_str();
	setBlockKeyboardLock = settings->GetSettingBool(L"BlockKeyboardLock", true);
	setWindowedPercent = settings->GetSettingInt(L"WindowedPercent", 70);
	setDxgiRewrite = settings->GetSettingInt(L"DxgiRewrite", 0);
	if (setWindowedPercent < 25 || setWindowedPercent > 95) setWindowedPercent = 70;

	// 托盘伪装：默认保持原样；设置后托盘图标与悬停名称按配置显示
	std::wstring trayIcon = settings->GetSettingStr(L"TrayIcon", L"", 512);
	setTrayIcon = trayIcon.c_str();
	std::wstring trayName = settings->GetSettingStr(L"TrayName", L"JiYuTrainer", 64);
	setTrayName = trayName.c_str();
}
void MainWindow::LoadSettingsToUi()
{
	if (setTopMost) { setTopMost = false;  on_event(btn_top, btn_top, HYPERLINK_CLICK, 0); }
	else { setTopMost = true;  on_event(btn_top, btn_top, HYPERLINK_CLICK, 0); }

	check_band_op.set_value(sciter::value(setBandAllRunOp));
	check_probit_close_window.set_value(sciter::value(setProhibitCloseWindow));
	check_probit_terminate_process.set_value(sciter::value(setProhibitKillProcess));

	check_allow_op.set_value(sciter::value(!setAllowAllRunOp));
	check_auto_update.set_value(sciter::value(setAutoUpdate));
	check_allow_control.set_value(sciter::value(setAllowControl));
	check_allow_monitor.set_value(sciter::value(setAllowMonitor));
	check_allow_top.set_value(sciter::value(setAllowGbTop));

	check_block_keyboard_lock.set_value(sciter::value(setBlockKeyboardLock));
	UpdateFakeScreenUi();
	UpdateWindowedSizeUi();
	UpdateDxgiRewriteUi();
}
void MainWindow::SaveSettings()
{
	setBandAllRunOp = check_band_op.get_value().get(false);
	setProhibitCloseWindow = check_probit_close_window.get_value().get(true);
	setProhibitKillProcess = check_probit_terminate_process.get_value().get(true);

	setAllowAllRunOp = !check_allow_op.get_value().get(true);
	
	setAutoUpdate = check_auto_update.get_value().get(true);
	setAllowControl = check_allow_control.get_value().get(false);
	setAllowMonitor = check_allow_monitor.get_value().get(false);
	setAllowGbTop = check_allow_top.get_value().get(false);

	SettingHlp *settings = currentApp->GetSettings();
	settings->SetSettingBool(L"TopMost", setTopMost);
	settings->SetSettingBool(L"AutoIncludeFullWindow", setAutoIncludeFullWindow);
	settings->SetSettingBool(L"AllowAllRunOp", setAllowAllRunOp);
	settings->SetSettingBool(L"AutoForceKill", setAutoForceKill);
	settings->SetSettingBool(L"AutoUpdate", setAutoUpdate);
	settings->SetSettingBool(L"AllowControl", setAllowControl);
	settings->SetSettingBool(L"AllowMonitor", setAllowMonitor);
	settings->SetSettingBool(L"AllowGbTop", setAllowGbTop);

	setBlockKeyboardLock = check_block_keyboard_lock.get_value().get(true);
	setFakeScreenEnabled = check_fake_screen.get_value().get(false);
	if (setFakeScreenEnabled && !FakeScreenImageUsable()) {
		setFakeScreenEnabled = false;
		ShowFastTip(L"<h4>请先选择可用的替换图片</h4>");
	}
	settings->SetSettingBool(L"BlockKeyboardLock", setBlockKeyboardLock);
	settings->SetSettingBool(L"FakeScreenEnabled", setFakeScreenEnabled);
	settings->SetSettingStr(L"FakeScreenImage", setFakeScreenImage);
	settings->SetSettingInt(L"WindowedPercent", setWindowedPercent);
	settings->SetSettingInt(L"DxgiRewrite", setDxgiRewrite);
	settings->SetSettingStr(L"TrayIcon", setTrayIcon);
	settings->SetSettingStr(L"TrayName", setTrayName);
	UpdateFakeScreenUi();
	UpdateDxgiRewriteUi();

	currentWorker->InitSettings();
}
void MainWindow::SaveSettingsOnQuit() 
{
	SettingHlp *settings = currentApp->GetSettings();
	settings->SetSettingBool(L"TopMost", setTopMost);
	settings->SetSettingBool(L"AllowGbTop", setAllowGbTop);
}
void MainWindow::ResetSettings()
{
	setAutoIncludeFullWindow = false;
	setAllowAllRunOp = false;
	setAutoForceKill = false;
	setAutoUpdate = true;
	setAllowControl = false;
	setAllowMonitor = true;
	setAllowGbTop = false;
	setProhibitKillProcess = true;
	setProhibitCloseWindow = true;
	setBandAllRunOp = false;
	setFakeScreenEnabled = false;
	setFakeScreenImage = L"";
	setBlockKeyboardLock = true;
	setWindowedPercent = 70;
	setTrayIcon = L"";
	setTrayName = L"JiYuTrainer";
	setDxgiRewrite = 0;

	LoadSettingsToUi();
	SaveSettings();
}


bool MainWindow::FakeScreenImageUsable() const
{
	if (setFakeScreenImage.empty()) return false;
	DWORD attr = GetFileAttributesW(setFakeScreenImage.c_str());
	if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) return false;
	return true;
}
void MainWindow::UpdateFakeScreenUi()
{
	check_fake_screen.set_value(sciter::value(setFakeScreenEnabled));
	std::wstring displayName = setFakeScreenImage;
	const size_t slash = displayName.find_last_of(L"\\/");
	if (slash != std::wstring::npos) displayName = displayName.substr(slash + 1);
	text_fakescreen_path.set_text(displayName.c_str());
	text_fakescreen_path.set_attribute("title", setFakeScreenImage.c_str());
	link_clear_fake_screen.set_attribute("style", setFakeScreenImage.empty() ? L"display: none;" : L"");
	text_fakescreen_status.set_attribute("style", L"");
	if (setFakeScreenEnabled && !FakeScreenImageUsable()) {
		text_fakescreen_status.set_text(L"图片不存在或不可读取，请重新选择");
		text_fakescreen_status.set_attribute("style", L"color:#d00;");
	}
	else if (setFakeScreenEnabled)
		text_fakescreen_status.set_text(L"保存后生效：教师将看到这张图片");
	else if (!setFakeScreenImage.empty())
		text_fakescreen_status.set_text(L"已选择图片，勾选「替换屏幕画面」并保存后生效");
	else
		text_fakescreen_status.set_text(L"未选择替换图片");
}
void MainWindow::UpdateWindowedSizeUi()
{
	WCHAR buf[64];
	swprintf_s(buf, L"%d%%", setWindowedPercent);
	link_windowed_size.set_text(buf);
}
void MainWindow::UpdateDxgiRewriteUi()
{
	const wchar_t* text = setDxgiRewrite == 2 ? L"改写" : (setDxgiRewrite == 1 ? L"仅记录" : L"关");
	link_dxgi_rewrite.set_text(text);
}

// ---------------------------------------------------------------------------
// 系统修复（移植自 Dzjs Trainer 的 Repair 模块，改为老 Sciter UI 呈现）
// 机房软件锁系统入口用的是同一批策略键，修复方式统一是「把那个值删掉」；
// 文件扩展名/隐藏文件属于资源管理器视图选项，需要显式写回 0/1。
// ---------------------------------------------------------------------------
static const wchar_t kSysPolicyKey[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System";
static const wchar_t kExplorerPolicyKey[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer";
static const wchar_t kCmdPolicyKey[] = L"SOFTWARE\\Policies\\Microsoft\\Windows\\System";
static const wchar_t kExplorerAdvancedKey[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced";
static const wchar_t kUninstallPolicyKey[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\Uninstall";
static const wchar_t kStoragePolicyKey[] = L"SYSTEM\\CurrentControlSet\\Control\\StorageDevicePolicies";
#define JT_IFEO_KEY(exe) L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\" exe

struct RepairOp {
	HKEY root;
	const wchar_t* key;
	const wchar_t* name;
	DWORD value;
	bool remove;
};
struct RepairEntry {
	const wchar_t* title;
	const wchar_t* detail;
	RepairOp ops[8];
};
static const RepairEntry kRepairEntries[] = {
	{ L"任务管理器", L"打开就提示「已被管理员禁用」。",
		{ { HKEY_CURRENT_USER, kSysPolicyKey, L"DisableTaskMgr", 0, true },
		  { HKEY_LOCAL_MACHINE, kSysPolicyKey, L"DisableTaskMgr", 0, true } } },
	{ L"注册表编辑器", L"regedit 一闪就关，或者直接报禁用。",
		{ { HKEY_CURRENT_USER, kSysPolicyKey, L"DisableRegistryTools", 0, true },
		  { HKEY_LOCAL_MACHINE, kSysPolicyKey, L"DisableRegistryTools", 0, true } } },
	{ L"命令提示符", L"cmd 刚开就消失，批处理跑不起来。",
		{ { HKEY_CURRENT_USER, kCmdPolicyKey, L"DisableCMD", 0, true },
		  { HKEY_LOCAL_MACHINE, kCmdPolicyKey, L"DisableCMD", 0, true } } },
	{ L"「运行」对话框", L"Win+R 弹「操作由于限制被取消」。",
		{ { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoRun", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoRun", 0, true } } },
	{ L"控制面板", L"control 和系统设置里的入口都打不开。",
		{ { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoControlPanel", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoControlPanel", 0, true } } },
	{ L"文件夹选项", L"「查看 → 选项」整项消失。",
		{ { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoFolderOptions", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoFolderOptions", 0, true },
		  { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoSetFolders", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoSetFolders", 0, true },
		  { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoFileMenu", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoFileMenu", 0, true } } },
	{ L"驱动器盘符", L"只有 C 盘，其它盘不见或者打不开。",
		{ { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoDrives", 0, true },
		  { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoViewOnDrive", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoDrives", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoViewOnDrive", 0, true } } },
	{ L"桌面右键菜单", L"右键桌面只剩「刷新」，新建都没有。",
		{ { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoViewContextMenu", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoViewContextMenu", 0, true } } },
	{ L"桌面图标", L"桌面一片空白，只剩任务栏和墙纸。",
		{ { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoDesktop", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoDesktop", 0, true } } },
	{ L"文件扩展名", L"所有文件都不显示后缀，分不清类型。",
		{ { HKEY_CURRENT_USER, kExplorerAdvancedKey, L"HideFileExt", 0, false } } },
	{ L"隐藏文件", L"隐藏文件和系统文件都看不见。",
		{ { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoHidden", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoHidden", 0, true },
		  { HKEY_CURRENT_USER, kExplorerAdvancedKey, L"Hidden", 1, false },
		  { HKEY_CURRENT_USER, kExplorerAdvancedKey, L"ShowSuperHidden", 1, false } } },
	{ L"显示设置", L"右键里的「显示设置」和控制面板的显示项被拿掉。",
		{ { HKEY_CURRENT_USER, kSysPolicyKey, L"NoDispCPL", 0, true },
		  { HKEY_LOCAL_MACHINE, kSysPolicyKey, L"NoDispCPL", 0, true } } },
	{ L"关机与注销", L"关机、重启、注销都找不到，只能长按电源。",
		{ { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoClose", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoClose", 0, true } } },
	{ L"Win 键", L"Win 键和 Win+R、Win+E 全都没反应。",
		{ { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoWinKeys", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoWinKeys", 0, true } } },
	{ L"任务栏右键", L"右键任务栏是空的，从这里进任务管理器也不行。",
		{ { HKEY_CURRENT_USER, kExplorerPolicyKey, L"NoTrayContextMenu", 0, true },
		  { HKEY_LOCAL_MACHINE, kExplorerPolicyKey, L"NoTrayContextMenu", 0, true } } },
	{ L"添加或删除程序", L"控制面板里卸载程序的入口不见了。",
		{ { HKEY_CURRENT_USER, kUninstallPolicyKey, L"NoAddRemovePrograms", 0, true },
		  { HKEY_LOCAL_MACHINE, kUninstallPolicyKey, L"NoAddRemovePrograms", 0, true } } },
	{ L"U 盘写保护", L"U 盘能读不能写，往里拷东西就报错。",
		{ { HKEY_LOCAL_MACHINE, kStoragePolicyKey, L"WriteProtect", 0, false } } },
	{ L"程序被劫持", L"任务管理器、regedit、cmd 点开没反应或弹出别的程序。",
		{ { HKEY_LOCAL_MACHINE, JT_IFEO_KEY(L"taskmgr.exe"), L"Debugger", 0, true },
		  { HKEY_LOCAL_MACHINE, JT_IFEO_KEY(L"regedit.exe"), L"Debugger", 0, true },
		  { HKEY_LOCAL_MACHINE, JT_IFEO_KEY(L"cmd.exe"), L"Debugger", 0, true },
		  { HKEY_LOCAL_MACHINE, JT_IFEO_KEY(L"msconfig.exe"), L"Debugger", 0, true },
		  { HKEY_LOCAL_MACHINE, JT_IFEO_KEY(L"control.exe"), L"Debugger", 0, true } } },
};
#undef JT_IFEO_KEY
static const int kRepairEntryCount = (int)(sizeof(kRepairEntries) / sizeof(kRepairEntries[0]));

struct RepairTool {
	const wchar_t* label;
	const wchar_t* command;
};
static const RepairTool kRepairTools[] = {
	{ L"控制面板", L"control.exe" },
	{ L"任务管理器", L"taskmgr.exe" },
	{ L"设备管理器", L"devmgmt.msc" },
	{ L"服务", L"services.msc" },
	{ L"事件查看器", L"eventvwr.msc" },
	{ L"注册表", L"regedit.exe" },
	{ L"组策略", L"gpedit.msc" },
	{ L"防火墙", L"wf.msc" },
	{ L"系统信息", L"msinfo32.exe" },
	{ L"磁盘管理", L"diskmgmt.msc" },
	{ L"命令提示符", L"cmd.exe" },
	{ L"程序和功能", L"appwiz.cpl" },
};
static const int kRepairToolCount = (int)(sizeof(kRepairTools) / sizeof(kRepairTools[0]));

static void NotifyPolicyChanged()
{
	SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
		reinterpret_cast<LPARAM>(L"Policy"), SMTO_ABORTIFHUNG, 600, nullptr);
}

// 当前是否处于被限制状态：策略值存在即算（IFEO 的 Debugger 是 REG_SZ，
// 只查存在性；视图选项类按 DWORD 与期望值比较）。
static bool IsRepairEntryLocked(int index)
{
	if (index < 0 || index >= kRepairEntryCount) return false;
	const RepairEntry& entry = kRepairEntries[index];
	for (int i = 0; i < 8; ++i) {
		const RepairOp& op = entry.ops[i];
		if (op.key == nullptr || op.name == nullptr) continue;
		HKEY handle = nullptr;
		REGSAM access = KEY_QUERY_VALUE;
		if (op.root == HKEY_LOCAL_MACHINE) access |= KEY_WOW64_64KEY;
		if (RegOpenKeyExW(op.root, op.key, 0, access, &handle) != ERROR_SUCCESS)
			continue;
		DWORD type = 0;
		DWORD data = 0;
		DWORD size = sizeof(data);
		const LONG query = RegQueryValueExW(handle, op.name, nullptr, &type, reinterpret_cast<LPBYTE>(&data), &size);
		RegCloseKey(handle);
		if (query != ERROR_SUCCESS && query != ERROR_MORE_DATA) continue;
		if (op.remove) return true;
		if (query == ERROR_MORE_DATA || type != REG_DWORD || data != op.value) return true;
	}
	return false;
}

// 0 = 本来就没锁，1 = 已放开，2 = 写不进去（多半是没有管理员权限）。
static int ApplyRepairEntry(int index, std::wstring* detail)
{
	if (index < 0 || index >= kRepairEntryCount) return 0;
	const RepairEntry& entry = kRepairEntries[index];
	int locked = 0;
	int changed = 0;
	DWORD lastError = ERROR_SUCCESS;
	for (int i = 0; i < 8; ++i) {
		const RepairOp& op = entry.ops[i];
		if (op.key == nullptr || op.name == nullptr) continue;
		HKEY handle = nullptr;
		// 主程序是 32 位：HKLM\SOFTWARE 会被重定向到 WOW6432Node，策略值在 64 位视图里。
		REGSAM access = KEY_QUERY_VALUE | KEY_SET_VALUE;
		if (op.root == HKEY_LOCAL_MACHINE) access |= KEY_WOW64_64KEY;
		if (RegOpenKeyExW(op.root, op.key, 0, access, &handle) != ERROR_SUCCESS)
			continue;
		DWORD type = 0;
		DWORD size = 0;
		const LONG query = RegQueryValueExW(handle, op.name, nullptr, &type, nullptr, &size);
		if (query != ERROR_SUCCESS && query != ERROR_MORE_DATA) {
			RegCloseKey(handle);
			continue;
		}
		++locked;
		LONG status = ERROR_SUCCESS;
		if (op.remove) {
			status = RegDeleteValueW(handle, op.name);
		} else {
			const DWORD data = op.value;
			status = RegSetValueExW(handle, op.name, 0, REG_DWORD,
				reinterpret_cast<const BYTE*>(&data), sizeof(data));
		}
		RegCloseKey(handle);
		if (status == ERROR_SUCCESS) ++changed;
		else lastError = static_cast<DWORD>(status);
	}
	if (locked == 0) {
		if (detail) *detail = L" —— 本来就没被锁";
		return 0;
	}
	if (changed == 0) {
		if (detail) *detail = lastError == ERROR_ACCESS_DENIED
			? L" —— 没有权限，请用管理员身份运行"
			: L" —— 写入失败";
		return 2;
	}
	if (detail) *detail = L" —— 已放开";
	return 1;
}

int MainWindow::RenderRepairList()
{
	std::wstring html;
	int lockedCount = 0;
	for (int i = 0; i < kRepairEntryCount; ++i) {
		const bool locked = IsRepairEntryLocked(i);
		if (locked) ++lockedCount;
		html += L"<div class=\"repair-row\"><div class=\"repair-info\"><div class=\"repair-title\"><b>";
		html += kRepairEntries[i].title;
		html += L"</b><span class=\"repair-state ";
		html += locked ? L"locked" : L"ok";
		html += L"\"><span class=\"dot\"></span>";
		html += locked ? L"被限制" : L"正常";
		html += L"</span></div><span>";
		html += kRepairEntries[i].detail;
		html += L"</span></div>";
		if (locked) {
			html += L"<a href=\"#\" id=\"repair_item_";
			html += std::to_wstring(i);
			html += L"\" class=\"btn-common repair-btn\">修复</a>";
		} else {
			html += L"<span class=\"repair-btn-ok\">正常</span>";
		}
		html += L"</div>";
	}
	html += L"<div class=\"repair-tools\"><b>系统工具</b><br/>";
	for (int i = 0; i < kRepairToolCount; ++i) {
		if (i) html += L"&nbsp;";
		html += L"<a href=\"#\" id=\"repair_tool_";
		html += std::to_wstring(i);
		html += L"\" class=\"text-info\">";
		html += kRepairTools[i].label;
		html += L"</a>";
	}
	html += L"</div>";
	LPCSTR utf8 = StringHlp::UnicodeToUtf8(html.c_str());
	repair_list.set_html((UCHAR*)utf8, (UINT)strlen(utf8));
	FreeStringPtr(utf8);
	return lockedCount;
}
void MainWindow::ShowRepairPanel()
{
	const int lockedCount = RenderRepairList();
	WCHAR text[96] = {};
	if (lockedCount == 0)
		wcscpy_s(text, L"未发现被限制的系统入口");
	else
		swprintf_s(text, L"检测到 %d 项被限制，可逐项修复或一键修复", lockedCount);
	repair_status.set_text(text);
	repair_message.set_attribute("class", L"window-extend-area with-mask upper shown");
}
void MainWindow::RunRepairOne(int index)
{
	if (index < 0 || index >= kRepairEntryCount) return;
	std::wstring detail;
	const int result = ApplyRepairEntry(index, &detail);
	std::wstring text = std::wstring(L"「") + kRepairEntries[index].title + L"」" + detail;
	if (currentLogger) {
		if (result == 1) currentLogger->LogInfo(L"系统修复：%s 已放开", kRepairEntries[index].title);
		else if (result == 2) currentLogger->LogWarn(L"系统修复：%s 写入失败", kRepairEntries[index].title);
	}
	NotifyPolicyChanged();
	RenderRepairList();
	repair_status.set_text(text.c_str());
	ShowFastTip(text.c_str());
}
void MainWindow::RunRepairAll()
{
	int fixedCount = 0, cleanCount = 0, failedCount = 0;
	for (int i = 0; i < kRepairEntryCount; ++i) {
		const int result = ApplyRepairEntry(i, nullptr);
		if (result == 1) ++fixedCount;
		else if (result == 0) ++cleanCount;
		else ++failedCount;
	}
	wchar_t text[192] = {};
	if (failedCount == 0) swprintf_s(text, L"已放开 %d 项，%d 项本来就是正常的", fixedCount, cleanCount);
	else swprintf_s(text, L"已放开 %d 项，%d 项没改动（需要管理员权限）", fixedCount, failedCount);
	if (currentLogger) currentLogger->LogInfo(L"系统修复：全量执行，放开 %d 项、正常 %d 项、失败 %d 项", fixedCount, cleanCount, failedCount);
	NotifyPolicyChanged();
	RenderRepairList();
	repair_status.set_text(text);
	ShowFastTip(text);
}
void MainWindow::OpenRepairTool(int index)
{
	if (index < 0 || index >= kRepairToolCount) return;
	const wchar_t* command = kRepairTools[index].command;
	const HINSTANCE result = ShellExecuteW(_hWnd, L"open", command, nullptr, nullptr, SW_SHOWNORMAL);
	if (reinterpret_cast<INT_PTR>(result) <= 32) {
		std::wstring text = std::wstring(L"打不开「") + kRepairTools[index].label + L"」";
		repair_status.set_text(text.c_str());
		if (currentLogger) currentLogger->LogWarn(L"系统工具：%s 启动失败", command);
		ShowFastTip(text.c_str());
	}
}

VOID WINAPI MainWindow::UpdateThread(LPVOID lpFiberParameter)
{
	MainWindow* self = (MainWindow*)lpFiberParameter;
	if (JUpdater_CheckInternet() && JUpdater_CheckUpdate(false) == UPDATE_STATUS_HAS_UPDATE)
		self->GetUpdateInfo();
}

void MainWindow::LogCallBack(const wchar_t * str, LogLevel level, LPARAM lParam)
{
	MainWindow*self = (MainWindow*)lParam;
	if (self && self->domComplete)  self->WriteLogItem(str, level);
	else self->currentLogger->WritePendingLog(str, level);
}
void MainWindow::WriteLogItem(const wchar_t * str, LogLevel level)
{
	sciter::dom::element newEle = status_area.create("div", str);
	switch (level)
	{
	case LogLevelText:newEle.set_attribute("class", L"text-black"); break;
	case LogLevelInfo:newEle.set_attribute("class", L"text-info");  break;
	case LogLevelWarn:newEle.set_attribute("class", L"text-warning");  break;
	case LogLevelError: newEle.set_attribute("class", L"text-danger");  break;
	}
	status_area.append(newEle);
	newEle.scroll_to_view();
}
void MainWindow::WritePendingLogs() {
	currentLogger->ResentNotCaputureLog();
}

int MainWindow::RunLoop()
{
	if (!isValid())
		return -1;

	// Main message loop:
	MSG msg;
	while (GetMessage(&msg, NULL, 0, 0) && isValid())
	{
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}

	return msg.lParam;
}
void MainWindow::Close()
{
	DestroyWindow(_hWnd);
}

//Tray

// 按 TrayIcon 设置加载托盘图标：
//   文件路径：LoadImage(LR_LOADFROMFILE)
//   system:<模块>,<资源ID>：LoadLibraryEx + LoadImage，直接复用系统图标资源
HICON MainWindow::LoadTrayIconFromSetting() {
	if (setTrayIcon.empty())
		return NULL;

	if (setTrayIcon.rfind(L"system:", 0) != 0)
		return (HICON)LoadImage(NULL, setTrayIcon.c_str(), IMAGE_ICON, 32, 32, LR_LOADFROMFILE);

	std::wstring spec = setTrayIcon.substr(7);
	size_t comma = spec.find(L',');
	if (comma == std::wstring::npos)
		return NULL;

	std::wstring module = spec.substr(0, comma);
	int resId = _wtoi(spec.c_str() + comma + 1);
	if (module.empty() || resId <= 0)
		return NULL;

	// 只从系统目录加载，避免当前目录同名 DLL 被劫持
	WCHAR sysDir[MAX_PATH] = { 0 };
	GetSystemDirectoryW(sysDir, MAX_PATH);
	std::wstring fullPath = std::wstring(sysDir) + L"\\" + module;

	HMODULE hMod = LoadLibraryExW(fullPath.c_str(), NULL,
		LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
	if (!hMod)
		return NULL;

	return (HICON)LoadImage(hMod, MAKEINTRESOURCE(resId), IMAGE_ICON, 32, 32, LR_SHARED);
}

void MainWindow::CreateTrayIcon(HWND hDlg) {
	if (setDoNotShowTrayIcon)
		return;

	// 托盘图标：优先用 ini 指定的 .ico 或系统图标，没有或加载失败时回退程序图标。
	// 支持两种写法：
	//   TrayIcon=C:\path\app.ico            —— 从文件加载
	//   TrayIcon=system:imageres.dll,2       —— 从系统模块加载（不额外占内存）
	HICON hTrayIcon = NULL;
	if (!setTrayIcon.empty())
		hTrayIcon = LoadTrayIconFromSetting();
	if (!hTrayIcon)
		hTrayIcon = LoadIcon(currentApp->GetInstance(), MAKEINTRESOURCE(IDI_APP));

	nid.cbSize = sizeof(nid);
	nid.hWnd = hDlg;
	nid.uID = 0;
	nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_INFO | NIF_TIP;
	nid.uCallbackMessage = WM_USER;
	nid.hIcon = hTrayIcon;
	lstrcpy(nid.szTip, setTrayName.empty() ? L"JiYuTrainer" : setTrayName.c_str());
	Shell_NotifyIcon(NIM_ADD, &nid);

	// 任务栏/窗口图标也跟随同一图标，避免悬停时露出原图标
	if (hTrayIcon) {
		SendMessage(hDlg, WM_SETICON, ICON_BIG, (LPARAM)hTrayIcon);
		SendMessage(hDlg, WM_SETICON, ICON_SMALL, (LPARAM)hTrayIcon);
	}
}
void MainWindow::ShowTrayBaloonTip(const wchar_t* title, const wchar_t* text) {
	if (setDoNotShowTrayIcon)
		return;

	lstrcpy(nid.szInfo, text);
	nid.dwInfoFlags = NIIF_NONE;
	lstrcpy(nid.szInfoTitle, title);
	Shell_NotifyIcon(NIM_MODIFY, &nid);
}

LRESULT CALLBACK MainWindow::wndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{

	//SCITER integration starts
	BOOL handled = FALSE;
	LRESULT lr = SciterProcND(hWnd, message, wParam, lParam, &handled);
	if (handled)
		return lr;
	//SCITER integration ends

	MainWindow* self = NULL;

	switch (message)
	{
	case WM_CREATE: {
		hWndMain = hWnd;
		self = (MainWindow*) lParam;

		//窗口居中
		RECT rect; GetWindowRect(hWnd, &rect);
		rect.left = (screenWidth - (rect.right - rect.left)) / 2;
		rect.top = (screenHeight - (rect.bottom - rect.top)) / 2 - 60;
		SetWindowPos(hWnd, HWND_TOP, rect.left, rect.top, 0, 0, SWP_NOSIZE);
		SetForegroundWindow(hWnd);

		return self->OnWmCreate();
	}
	case WM_COMMAND:  self = ptr(hWnd);  self->OnWmCommand(wParam); break;
	case WM_COPYDATA: {
		self = ptr(hWnd);
		PCOPYDATASTRUCT  pCopyDataStruct = (PCOPYDATASTRUCT)lParam;
		if (pCopyDataStruct->cbData > 0)
		{
			WCHAR recvData[256] = { 0 };
			wcsncpy_s(recvData, (WCHAR *)pCopyDataStruct->lpData, pCopyDataStruct->cbData);
			if (self->currentWorker) self->currentWorker->HandleMessageFromVirus(recvData);
		}
		break;
	}
	case WM_SHOWWINDOW: {
		self = ptr(hWnd);
		if (wParam)
		{
			sciter::dom::element root(self->get_root());
			root.call_function("showWindow");

			if (self->_firstShow)
			{
				self->OnFirstShow();
				self->_firstShow = false;
			}
		}
		break;
	}
	case WM_SYSCOMMAND: {
		self = ptr(hWnd);
		switch (wParam)
		{
		case SC_RESTORE: ShowWindow(hWnd, SW_RESTORE); SetForegroundWindow(hWnd); return TRUE;
		case SC_MINIMIZE:  ShowWindow(hWnd, SW_MINIMIZE);  return TRUE;
		case SC_CLOSE: {
			ShowWindow(hWnd, SW_HIDE);
			if (!self->setTopMost) SetWindowPos(hWnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
			if (!self->hideTipShowed) {
				self->ShowTrayBaloonTip(L"JiYu Trainer 提示", L"窗口隐藏到此处了，双击这里显示主界面");
				self->hideTipShowed = true;
			}
			return TRUE;
		}
		default: return DefWindowProc(hWnd, message, wParam, lParam);
		}
		break;
	}
	case WM_HOTKEY: self = ptr(hWnd);  self->OnWmHotKey(wParam); break;
	case WM_DESTROY: self = ptr(hWnd); self->OnWmDestroy(); break;
	case WM_TIMER:  self = ptr(hWnd); self->OnWmTimer(wParam);
	case WM_USER: self = ptr(hWnd); self->OnWmUser(wParam, lParam); break;
	case WM_MY_WND_CLOSE: {
		self = ptr(hWnd);
		void* wnd = (void*)wParam;
		if (wnd == static_cast<CommonWindow*>(self->currentHelpWindow)) {
			self->currentHelpWindow->Release();
			self->currentHelpWindow = nullptr;
		}
		if (wnd == static_cast<CommonWindow*>(self->currentAttackWindow)) {
			self->currentAttackWindow->Release();
			self->currentAttackWindow = nullptr;
		}
		break;
	}
	case WM_QUERYENDSESSION: {
		DestroyWindow(hWnd);
		break;
	}
	case WM_DISPLAYCHANGE: {
		self = ptr(hWnd);
		screenWidth = GetSystemMetrics(SM_CXSCREEN);
		screenHeight = GetSystemMetrics(SM_CYSCREEN);
		if (self->currentWorker) self->currentWorker->UpdateScreenSize();
		break;
	}
	case WM_CLOSE: return TRUE;
	}
	return DefWindowProc(hWnd, message, wParam, lParam);
}
