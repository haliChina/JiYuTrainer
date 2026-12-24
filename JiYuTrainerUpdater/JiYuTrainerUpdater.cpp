// JiYuTrainerUpdater.cpp : 更新器（研究分支：在线更新已禁用）
//
// 原实现通过内置的第三方 HTTP 库向原作者的更新服务器查询并下载更新：
// 明文 HTTP、无签名校验，且 fork 后仍指向原作者服务器。
// 研究分支不提供在线更新：这里保留导出接口供 UI 调用，但全部返回「无更新」，
// 不发起任何网络请求。分发请从源码构建或使用本仓 CI 产物，并自行校验 SHA256。

#include "stdafx.h"
#include "JiYuTrainerUpdater.h"
#include "../JiYuTrainer/AppPublic.h"
#include "../JiYuTrainer/JiYuTrainer.h"
#include "../JiYuTrainer/StringHlp.h"
#include "../JiYuTrainer/PathHelper.h"
#include "../JiYuTrainer/SysHlp.h"
#include <Wininet.h>

JTApp* appCurrent = nullptr;
Logger* appLogger = nullptr;

UPEXPORT_CFUNC(BOOL) JUpdater_CheckInternet()
{
	return InternetGetConnectedState(NULL, 0);
}

UPEXPORT_CFUNC(BOOL) JUpdater_CheckUpdate(bool byUser)
{
	// 研究分支禁用在线更新：不发起任何网络请求，直接视为已是最新。
	(void)byUser;
	return UPDATE_STATUS_LATEST;
}

UPEXPORT_CFUNC(BOOL) JUpdater_GetUpdateNew(LPCSTR buffer, size_t maxCount)
{
	// 接口参数是 const 指针，这里不写缓冲；无更新内容时直接返回 FALSE。
	UNREFERENCED_PARAMETER(buffer);
	UNREFERENCED_PARAMETER(maxCount);
	return FALSE;
}

UPEXPORT_CFUNC(LPCWSTR) JUpdater_GetUpdateNewVer()
{
	return L"";
}

UPEXPORT_CFUNC(BOOL) JUpdater_DownLoadUpdateFile(UpdateDownloadCallback callBack, LPARAM lpararm)
{
	if (callBack) callBack(L"", lpararm, UPDATE_STATUS_NOT_SUPPORT);
	return FALSE;
}

UPEXPORT_CFUNC(BOOL) JUpdater_Updatering()
{
	return FALSE;
}

UPEXPORT_CFUNC(BOOL) JUpdater_CancelDownLoadUpdateFile()
{
	return FALSE;
}

UPEXPORT_CFUNC(BOOL) JUpdater_RunInstallion()
{
	return FALSE;
}
