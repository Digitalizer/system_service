#ifndef _K_SYSTEM_SERVICE_H_
#define _K_SYSTEM_SERVICE_H_

class k_system_service
{
    friend VOID WINAPI ServiceMain(DWORD argc, LPTSTR* argv);

public:
            k_system_service    () = delete;

            k_system_service    (const wchar_t* name, const wchar_t* display);
           ~k_system_service    ();

    bool    run                 (void);
    bool    install             (const wchar_t* param, bool auto_start);
    bool    uninstall           (void);

    HANDLE  service_stop        (void) { return g_ServiceStopEvent; }


    ////////
protected:
    virtual bool service_startup(DWORD argc, LPTSTR* argv) { return true; }
    virtual bool service_main   (void) { Sleep(100); return true; }
    virtual void serice_cleanup (void) {}
    ////////


private:
    static VOID WINAPI ServiceCtrlHandler   (DWORD dwCtrl);
    static VOID WINAPI ServiceMain          (DWORD argc, LPTSTR* argv);
private:
    static k_system_service*       g_service;
    static SERVICE_STATUS          g_ServiceStatus;
    static SERVICE_STATUS_HANDLE   g_StatusHandle;
    static HANDLE                  g_ServiceStopEvent;

protected:
    std::wstring _service_name;
    std::wstring _display_name;
};

#endif