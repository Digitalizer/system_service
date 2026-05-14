#include <Windows.h>
#include <assert.h>
#include <tchar.h>

#include <string>

#include "k_system_service.h"

k_system_service*       k_system_service::g_service          = NULL;
SERVICE_STATUS          k_system_service::g_ServiceStatus    = { 0 };
SERVICE_STATUS_HANDLE   k_system_service::g_StatusHandle     = NULL;
HANDLE                  k_system_service::g_ServiceStopEvent = INVALID_HANDLE_VALUE;

k_system_service::k_system_service(const wchar_t* name, const wchar_t* display)
{
    assert(name);
    assert(display);

    _service_name = name;
    _display_name = display;

    assert(g_service == NULL);
    g_service = this;

    assert(g_ServiceStopEvent == INVALID_HANDLE_VALUE);
    g_ServiceStopEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
}

k_system_service::~k_system_service()
{
    assert(g_service          != NULL);
    assert(g_ServiceStopEvent != INVALID_HANDLE_VALUE);

    DeleteObject(g_ServiceStopEvent);
                 g_ServiceStopEvent = INVALID_HANDLE_VALUE;

    g_service = NULL;
}

bool k_system_service::run(void)
{
    SERVICE_TABLE_ENTRY ServiceTable[] =
    {
        {LPWSTR(_service_name.c_str()), (LPSERVICE_MAIN_FUNCTION)ServiceMain},
        {NULL, NULL}
    };

    if(StartServiceCtrlDispatcher(ServiceTable) == FALSE)
    {
        return false;
    }

    return true;
}

bool k_system_service::install(const wchar_t* param, bool auto_start)
{
    bool rc = false;

    SC_HANDLE schSCManager = NULL;
    SC_HANDLE schService   = NULL;

    try
    {
        std::wstring service_string;

        {
            TCHAR module[MAX_PATH];

            GetModuleFileName(NULL, module, MAX_PATH);

            service_string  = L"\"";
            service_string += module;
            service_string += L"\" ";
            service_string += param;
        }

        if((schSCManager = OpenSCManager(NULL, NULL, SC_MANAGER_ALL_ACCESS)) == NULL)
        {
            throw L"FAILED: OpenSCManager()";
        }

        schService = CreateService(schSCManager,                        // handle to SCM database
                                   _service_name.c_str(),              // name of service to start
                                   _display_name.c_str(),              // display name
                                   SERVICE_ALL_ACCESS,                  // desired access
                                   SERVICE_WIN32_OWN_PROCESS,           // service type
                                   auto_start ? SERVICE_AUTO_START : 0, // start type
                                   SERVICE_ERROR_NORMAL,                // error control type
                                   service_string.c_str(),              // service's binary
                                   NULL,                                // no load ordering group
                                   NULL,                                // no tag identifier
                                   NULL,                                // no dependencies
                                   NULL,                                // LocalSystem account
                                   NULL);                               // no password

        if(schService == NULL)
        {
            throw L"FAILED: CreateService()";
        }

        rc = true;
    }

    catch(const wchar_t* e)
    {
        {
            std::wstring msg;

            msg  = L"SERVICE: " + _service_name + L"\n";
            msg += L"DISPLAY: " + _display_name + L"\n";
            msg += L"ERROR  : ";
            msg += e;

            OutputDebugString(msg.c_str());
        }

        rc = false;
    }

    if(schService)
    {
        CloseServiceHandle(schService);
    }

    if(schSCManager)
    {
        CloseServiceHandle(schSCManager);
    }

    return rc;
}

bool k_system_service::uninstall(void)
{
    bool rc = false;

    SC_HANDLE schSCManager = NULL;
    SC_HANDLE schService   = NULL;

    try
    {
        if((schSCManager = OpenSCManager(NULL, NULL, SC_MANAGER_ALL_ACCESS)) == NULL)
        {
            throw L"FAILED: OpenSCManager()";
        }

        if((schService = OpenService(schSCManager, _service_name.c_str(), SERVICE_STOP | DELETE)) == NULL)
        {
            throw L"FAILED: OpenService()";
        }

        {
            SERVICE_STATUS status;

            ControlService(schService, SERVICE_CONTROL_STOP, &status);

            if(DeleteService(schService))
            {
                rc = true;
            }
        }
    }

    catch(const wchar_t* e)
    {
        {
            std::wstring msg;

            msg  = L"SERVICE: " + _service_name + L"\n";
            msg += L"DISPLAY: " + _display_name + L"\n";
            msg += L"ERROR  : ";
            msg += e;

            OutputDebugString(msg.c_str());
        }

        rc = false;
    }

    if(schService)
    {
        CloseServiceHandle(schService);
    }

    if(schSCManager)
    {
        CloseServiceHandle(schSCManager);
    }

    return rc;
}

VOID WINAPI k_system_service::ServiceCtrlHandler(DWORD dwCtrl)
{
    switch(dwCtrl)
    {
        case SERVICE_CONTROL_STOP:
            if(g_ServiceStatus.dwCurrentState == SERVICE_RUNNING)
            {
                g_ServiceStatus.dwCurrentState = SERVICE_STOP_PENDING;
                SetServiceStatus(g_StatusHandle, &g_ServiceStatus);
                SetEvent(g_ServiceStopEvent);
            }
            break;

        default:
            break;
    }
}

VOID WINAPI k_system_service::ServiceMain(DWORD argc, LPTSTR* argv)
{
    assert(g_service          != NULL);
    assert(g_ServiceStopEvent != INVALID_HANDLE_VALUE);

    OutputDebugString(L"ENTER: ServiceMain()");

    if(argc > 0)
    {
        std::wstring args;

        for(DWORD i = 0; i < argc; i++)
        {
            if(i != 0)
            {
                args += L"\n";
            }
            args += L"PARAM ";
            args += std::to_wstring(i);
            args += L" - ";
            args += argv[i];
        }

        OutputDebugString(args.c_str());
    }

    g_StatusHandle = RegisterServiceCtrlHandler(g_service->_service_name.c_str(), ServiceCtrlHandler);

    if(g_StatusHandle == NULL)
    {
        std::wstring msg;

        msg  = L"SERVICE: " + g_service->_service_name + L"\n";
        msg += L"DISPLAY: " + g_service->_display_name + L"\n";
        msg += L"ERROR  : FAILED: RegisterServiceCtrlHandler()";

        OutputDebugString(msg.c_str());
        return;
    }

    g_ServiceStatus.dwServiceType             = SERVICE_WIN32_OWN_PROCESS;
    g_ServiceStatus.dwControlsAccepted        = SERVICE_ACCEPT_STOP;
    g_ServiceStatus.dwWin32ExitCode           = NO_ERROR;
    g_ServiceStatus.dwServiceSpecificExitCode = 0;

    // 서비스 시작 중 알림
    g_ServiceStatus.dwCurrentState = SERVICE_START_PENDING;
    SetServiceStatus(g_StatusHandle, &g_ServiceStatus);

    if(g_service->service_startup(argc, argv))
    {
        // 서비스 실행 중 알림
        g_ServiceStatus.dwCurrentState = SERVICE_RUNNING;
        SetServiceStatus(g_StatusHandle, &g_ServiceStatus);

        while(WaitForSingleObject(g_ServiceStopEvent, 0) == WAIT_TIMEOUT)
        {
            g_service->service_main();
        }

        // 서비스 종료 중 알림
        g_ServiceStatus.dwCurrentState = SERVICE_STOP_PENDING;
        SetServiceStatus(g_StatusHandle, &g_ServiceStatus);

        g_service->serice_cleanup();
    }

    // 서비스 종료 알림
    g_ServiceStatus.dwCurrentState = SERVICE_STOPPED;
    SetServiceStatus(g_StatusHandle, &g_ServiceStatus);

    OutputDebugString(L"LEAVE: ServiceMain()");
}