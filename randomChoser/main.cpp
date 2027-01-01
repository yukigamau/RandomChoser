#include <Windows.h>
import dataread;

import std;
import window;

using std::exception, std::string, std::wstring;
using window::moreControlTurnOn, window::Gdi, window::wps;

int WinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPSTR lpCmdLine, _In_ int nCmdshow)
{
	moreControlTurnOn();
	
	// 启用GDI+
	Gdi gdi;

	try
	{
		dataread::data.ini();
	}
	catch (const std::exception&)
	{
		MessageBox(nullptr, L"无法读取 database.db，请检查文件及目录权限。", L"点名器", MB_ICONERROR);
		return 1;
	}
	wps.ini(hInstance);
	wps.createWindow(hInstance);

	// 消息循环
	MSG msg = {};
	int status;
	while ((status = GetMessage(&msg, nullptr, 0, 0)) > 0)
	{
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}
	return status < 0 ? 1 : static_cast<int>(msg.wParam);
}
