module;
#include <Windows.h>
export module window:windowRestart;

export namespace window
{
    void restart()
    {
        wchar_t path[MAX_PATH];
        DWORD length = GetModuleFileName(nullptr, path, MAX_PATH);
        if (!length || length >= MAX_PATH)
        {
            MessageBox(nullptr, L"已保存，请手动重启应用。", L"点名器", MB_ICONWARNING);
            PostQuitMessage(0);
            return;
        }

        STARTUPINFO si = { sizeof(si) };
        PROCESS_INFORMATION pi;

        bool ifCreateProcess = CreateProcess(
            path,       // 当前程序路径
            nullptr,    // 参数（可自定义）
            nullptr, nullptr,
            FALSE,
            0,
            nullptr,
            nullptr,
            &si,
            &pi);

        if (!ifCreateProcess)
        {
            MessageBox(nullptr, L"已保存，请手动重启应用。", L"点名器", MB_ICONWARNING);
            PostQuitMessage(0);
            return;
        }

        // 新进程启动成功，关闭句柄
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);

        PostQuitMessage(0);
    }
}
