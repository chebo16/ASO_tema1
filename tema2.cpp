/*TEMĂ OBLIGATORIE ❗ 
Să se proiecteze o aplicație (powershell, cmd, MSVC/C++ preferabil) care să identifice toate serviciile sistem care rulează la modul curent pe mașină*/

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsvc.h>

#include <algorithm>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

struct ServiceInfo {
    std::string name;
    std::string displayName;
    std::string startType;
    DWORD pid;
};

static std::string StartTypeToString(DWORD type) {
    switch (type) {
        case SERVICE_AUTO_START:   return "Automat";
        case SERVICE_DEMAND_START: return "Manual";
        case SERVICE_DISABLED:     return "Dezactivat";
        case SERVICE_BOOT_START:   return "Boot";
        case SERVICE_SYSTEM_START: return "System";
        default:                   return "Necunoscut";
    }
}

static std::string GetStartType(SC_HANDLE hScm, const std::string& serviceName) {
    SC_HANDLE hSvc = OpenServiceA(hScm, serviceName.c_str(), SERVICE_QUERY_CONFIG);
    if (!hSvc)
        return "N/A";

    DWORD needed = 0;
    QueryServiceConfigA(hSvc, nullptr, 0, &needed);

    if (needed == 0) {
        CloseServiceHandle(hSvc);
        return "N/A";
    }

    std::vector<BYTE> buffer(needed);
    QUERY_SERVICE_CONFIGA* config =
        reinterpret_cast<QUERY_SERVICE_CONFIGA*>(buffer.data());

    std::string result = "N/A";

    if (QueryServiceConfigA(hSvc, config, needed, &needed)) {
        result = StartTypeToString(config->dwStartType);
    }

    CloseServiceHandle(hSvc);
    return result;
}

static std::vector<ServiceInfo> GetRunningServices(SC_HANDLE hScm) {
    std::vector<ServiceInfo> services;

    DWORD bytesNeeded = 0;
    DWORD servicesReturned = 0;
    DWORD resumeHandle = 0;

    EnumServicesStatusExA(
        hScm,
        SC_ENUM_PROCESS_INFO,
        SERVICE_WIN32,
        SERVICE_ACTIVE,
        nullptr,
        0,
        &bytesNeeded,
        &servicesReturned,
        &resumeHandle,
        nullptr
    );

    DWORD err = GetLastError();
    if (err != ERROR_MORE_DATA) {
        std::cerr << "Eroare initiala EnumServicesStatusEx: " << err << "\n";
        return services;
    }

    std::vector<BYTE> buffer(bytesNeeded);

    BOOL success = EnumServicesStatusExA(
        hScm,
        SC_ENUM_PROCESS_INFO,
        SERVICE_WIN32,
        SERVICE_ACTIVE,
        buffer.data(),
        static_cast<DWORD>(buffer.size()),
        &bytesNeeded,
        &servicesReturned,
        &resumeHandle,
        nullptr
    );

    if (!success) {
        std::cerr << "Eroare la enumerarea serviciilor: " << GetLastError() << "\n";
        return services;
    }

    ENUM_SERVICE_STATUS_PROCESSA* entries =
        reinterpret_cast<ENUM_SERVICE_STATUS_PROCESSA*>(buffer.data());

    for (DWORD i = 0; i < servicesReturned; i++) {
        ServiceInfo info;

        info.name = entries[i].lpServiceName;
        info.displayName = entries[i].lpDisplayName;
        info.pid = entries[i].ServiceStatusProcess.dwProcessId;
        info.startType = GetStartType(hScm, info.name);

        services.push_back(info);
    }

    std::sort(services.begin(), services.end(),
        [](const ServiceInfo& a, const ServiceInfo& b) {
            return a.displayName < b.displayName;
        });

    return services;
}

static std::string CurrentTimestamp() {
    time_t now = time(nullptr);
    tm localTime{};
    localtime_s(&localTime, &now);

    char buffer[64];
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &localTime);

    return buffer;
}

static void PrintServices(const std::vector<ServiceInfo>& services, std::ostream& out) {
    const int W_NR = 5;
    const int W_NAME = 35;
    const int W_DISPLAY = 45;
    const int W_PID = 10;
    const int W_START = 14;

    auto separator = [&]() {
        out << "+"
            << std::string(W_NR + 2, '-')
            << "+"
            << std::string(W_NAME + 2, '-')
            << "+"
            << std::string(W_DISPLAY + 2, '-')
            << "+"
            << std::string(W_PID + 2, '-')
            << "+"
            << std::string(W_START + 2, '-')
            << "+\n";
    };

    auto row = [&](const std::string& nr,
                   const std::string& name,
                   const std::string& display,
                   const std::string& pid,
                   const std::string& startType) {
        out << "| "
            << std::left << std::setw(W_NR) << nr
            << " | "
            << std::setw(W_NAME) << name.substr(0, W_NAME)
            << " | "
            << std::setw(W_DISPLAY) << display.substr(0, W_DISPLAY)
            << " | "
            << std::setw(W_PID) << pid
            << " | "
            << std::setw(W_START) << startType
            << " |\n";
    };

    separator();
    row("Nr.", "Nume serviciu", "Nume afisat", "PID", "Tip pornire");
    separator();

    int index = 1;
    for (const auto& service : services) {
        row(
            std::to_string(index++),
            service.name,
            service.displayName,
            std::to_string(service.pid),
            service.startType
        );
    }

    separator();

    out << "\nTotal servicii active: " << services.size() << "\n";
}

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(CP_UTF8);

    std::string outputFile;

    if (argc >= 2) {
        outputFile = argv[1];
    }

    SC_HANDLE hScm = OpenSCManagerA(
        nullptr,
        nullptr,
        SC_MANAGER_ENUMERATE_SERVICE
    );

    if (!hScm) {
        DWORD err = GetLastError();

        std::cerr << "Nu s-a putut deschide Service Control Manager.\n";
        std::cerr << "Cod eroare: " << err << "\n";

        if (err == ERROR_ACCESS_DENIED) {
            std::cerr << "Rulati programul cu drepturi de Administrator.\n";
        }

        return 1;
    }

    std::vector<ServiceInfo> services = GetRunningServices(hScm);

    CloseServiceHandle(hScm);

    std::string header =
        "===== SERVICII WINDOWS CARE RULEAZA IN MOMENTUL CURENT =====\n"
        "Data si ora scanarii: " + CurrentTimestamp() + "\n";

    std::cout << "\n" << header << "\n";
    PrintServices(services, std::cout);

    if (!outputFile.empty()) {
        std::ofstream file(outputFile, std::ios::out | std::ios::trunc);

        if (file.is_open()) {
            file << header << "\n";
            PrintServices(services, file);
            std::cout << "\nRezultatul a fost exportat in fisierul: "
                      << outputFile << "\n";
        } else {
            std::cerr << "\nNu s-a putut crea fisierul de export.\n";
        }
    }

    return 0;
}
