/*
 * ClusterS2DAuditor.cpp
 *
 * Outil d'audit de clusters Storage Spaces Direct (S2D)
 * Vérifie santé cluster, nœuds, CSV, quorum, RDMA, alertes S2D
 *
 * Développé par: Ayi NEDJIMI Consultants
 * Date: 2025
 *
 * USAGE STRICTEMENT LIMITÉ AUX ENVIRONNEMENTS LAB-CONTROLLED
 * Nécessite privilèges administrateur et accès au cluster
 */

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_DCOM

#include <windows.h>
#include <commctrl.h>
#include <comdef.h>
#include <wbemidl.h>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <mutex>
#include <thread>
#include <atomic>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "wbemuuid.lib")

// Configuration
constexpr int WINDOW_WIDTH = 1200;
constexpr int WINDOW_HEIGHT = 700;
constexpr int BUTTON_HEIGHT = 30;

// IDs des contrôles
constexpr int ID_LISTVIEW = 5001;
constexpr int ID_BTN_AUDIT = 5002;
constexpr int ID_BTN_EXPORT = 5003;
constexpr int ID_BTN_TEST = 5004;
constexpr int ID_STATUSBAR = 5005;

// Structure de nœud de cluster
struct ClusterNode {
    std::wstring name;
    std::wstring state;
    std::wstring csv;
    std::wstring witness;
    std::wstring s2dHealth;
    std::wstring alerts;
};

// Variables globales
HWND g_hMainWindow = nullptr;
HWND g_hListView = nullptr;
HWND g_hStatusBar = nullptr;
std::vector<ClusterNode> g_nodes;
std::mutex g_nodesMutex;
std::wstring g_logFilePath;
std::wstring g_clusterName;
std::atomic<bool> g_auditing(false);

// Logging
void LogMessage(const std::wstring& message) {
    std::wofstream logFile(g_logFilePath, std::ios::app);
    if (logFile.is_open()) {
        SYSTEMTIME st;
        GetLocalTime(&st);
        logFile << std::setfill(L'0')
                << std::setw(4) << st.wYear << L"-"
                << std::setw(2) << st.wMonth << L"-"
                << std::setw(2) << st.wDay << L" "
                << std::setw(2) << st.wHour << L":"
                << std::setw(2) << st.wMinute << L":"
                << std::setw(2) << st.wSecond << L" - "
                << message << std::endl;
    }
}

// Initialiser chemin de log
void InitializeLogPath() {
    wchar_t tempPath[MAX_PATH];
    GetTempPathW(MAX_PATH, tempPath);
    g_logFilePath = std::wstring(tempPath) + L"WinTools_ClusterS2DAuditor_log.txt";
    LogMessage(L"=== Démarrage de ClusterS2DAuditor ===");
}

// Mettre à jour la barre de statut
void UpdateStatusBar(const std::wstring& text) {
    if (g_hStatusBar) {
        SendMessageW(g_hStatusBar, SB_SETTEXTW, 0, (LPARAM)text.c_str());
    }
}

// Exécuter une commande PowerShell et capturer la sortie
std::wstring ExecutePowerShellCommand(const std::wstring& command) {
    std::wstring fullCommand = L"powershell.exe -NoProfile -NonInteractive -Command \"" + command + L"\"";

    SECURITY_ATTRIBUTES sa = { sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
    HANDLE hRead, hWrite;

    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) {
        LogMessage(L"Erreur CreatePipe");
        return L"";
    }

    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si = { sizeof(STARTUPINFOW) };
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdOutput = hWrite;
    si.hStdError = hWrite;
    si.wShowWindow = SW_HIDE;

    PROCESS_INFORMATION pi = {};

    if (!CreateProcessW(nullptr, const_cast<LPWSTR>(fullCommand.c_str()),
                       nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                       nullptr, nullptr, &si, &pi)) {
        CloseHandle(hRead);
        CloseHandle(hWrite);
        LogMessage(L"Erreur CreateProcess pour PowerShell");
        return L"";
    }

    CloseHandle(hWrite);

    std::string output;
    char buffer[4096];
    DWORD bytesRead;

    while (ReadFile(hRead, buffer, sizeof(buffer) - 1, &bytesRead, nullptr) && bytesRead > 0) {
        buffer[bytesRead] = '\0';
        output += buffer;
    }

    CloseHandle(hRead);
    WaitForSingleObject(pi.hProcess, 30000); // Timeout 30s
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    // Conversion simple ASCII -> Unicode (pour simplifier)
    return std::wstring(output.begin(), output.end());
}

// Parser la sortie Get-Cluster
void ParseClusterInfo(const std::wstring& output) {
    // Extraire le nom du cluster (ligne "Name : ClusterName")
    size_t pos = output.find(L"Name");
    if (pos != std::wstring::npos) {
        size_t colonPos = output.find(L":", pos);
        if (colonPos != std::wstring::npos) {
            size_t endPos = output.find(L"\n", colonPos);
            g_clusterName = output.substr(colonPos + 1, endPos - colonPos - 1);
            // Trim whitespace
            g_clusterName.erase(0, g_clusterName.find_first_not_of(L" \t\r\n"));
            g_clusterName.erase(g_clusterName.find_last_not_of(L" \t\r\n") + 1);
        }
    }

    LogMessage(L"Cluster détecté: " + g_clusterName);
}

// Parser la sortie Get-ClusterNode
std::vector<std::wstring> ParseClusterNodes(const std::wstring& output) {
    std::vector<std::wstring> nodes;

    // Parsing simplifié ligne par ligne
    std::wistringstream stream(output);
    std::wstring line;
    bool headerPassed = false;

    while (std::getline(stream, line)) {
        // Skip headers
        if (!headerPassed && (line.find(L"Name") != std::wstring::npos ||
                             line.find(L"----") != std::wstring::npos)) {
            headerPassed = true;
            continue;
        }

        if (headerPassed && !line.empty() && line.find_first_not_of(L" \t\r\n") != std::wstring::npos) {
            // Extraire le premier mot (nom du nœud)
            std::wistringstream lineStream(line);
            std::wstring nodeName;
            lineStream >> nodeName;
            if (!nodeName.empty() && nodeName != L"Name") {
                nodes.push_back(nodeName);
            }
        }
    }

    return nodes;
}

// Parser la sortie Get-ClusterSharedVolume
std::wstring ParseCSVInfo(const std::wstring& output) {
    int csvCount = 0;
    std::wistringstream stream(output);
    std::wstring line;

    while (std::getline(stream, line)) {
        if (line.find(L"C:\\ClusterStorage") != std::wstring::npos ||
            line.find(L"Volume") != std::wstring::npos) {
            csvCount++;
        }
    }

    return std::to_wstring(csvCount) + L" CSV";
}

// Parser la sortie Get-ClusterQuorum
std::wstring ParseQuorumInfo(const std::wstring& output) {
    if (output.find(L"Disk") != std::wstring::npos) {
        return L"Disque témoin";
    } else if (output.find(L"Cloud") != std::wstring::npos) {
        return L"Témoin cloud";
    } else if (output.find(L"FileShare") != std::wstring::npos) {
        return L"Témoin partage";
    } else if (output.find(L"NodeMajority") != std::wstring::npos) {
        return L"Majorité nœuds";
    } else if (output.find(L"NodeAndDiskMajority") != std::wstring::npos) {
        return L"Nœuds + Disque";
    }
    return L"Inconnu";
}

// Vérifier la santé S2D
std::wstring CheckS2DHealth() {
    std::wstring cmd = L"Get-StorageSubSystem | Where-Object {$_.FriendlyName -like '*Cluster*'} | Select-Object -ExpandProperty HealthStatus";
    std::wstring output = ExecutePowerShellCommand(cmd);

    if (output.find(L"Healthy") != std::wstring::npos) {
        return L"Sain";
    } else if (output.find(L"Warning") != std::wstring::npos) {
        return L"Avertissement";
    } else if (output.find(L"Unhealthy") != std::wstring::npos) {
        return L"Défaillant";
    }

    return L"Inconnu";
}

// Vérifier les alertes S2D
std::wstring CheckS2DAlerts() {
    std::wstring cmd = L"Get-StorageJob | Where-Object {$_.JobState -eq 'Running'} | Select-Object -ExpandProperty Name";
    std::wstring output = ExecutePowerShellCommand(cmd);

    std::wstring alerts;

    if (output.find(L"Repair") != std::wstring::npos) {
        alerts += L"[Réparation en cours] ";
    }
    if (output.find(L"Rebalance") != std::wstring::npos) {
        alerts += L"[Rééquilibrage] ";
    }

    // Vérifier disques degraded
    cmd = L"Get-PhysicalDisk | Where-Object {$_.HealthStatus -ne 'Healthy'} | Measure-Object | Select-Object -ExpandProperty Count";
    output = ExecutePowerShellCommand(cmd);
    int degradedCount = 0;
    try {
        degradedCount = std::stoi(output);
    } catch (...) {}

    if (degradedCount > 0) {
        alerts += L"[" + std::to_wstring(degradedCount) + L" disque(s) dégradé(s)] ";
    }

    return alerts.empty() ? L"Aucune" : alerts;
}

// Vérifier RDMA
std::wstring CheckRDMA() {
    std::wstring cmd = L"Get-NetAdapter | Where-Object {$_.RdmaEnabled -eq $true} | Measure-Object | Select-Object -ExpandProperty Count";
    std::wstring output = ExecutePowerShellCommand(cmd);

    int rdmaCount = 0;
    try {
        rdmaCount = std::stoi(output);
    } catch (...) {}

    if (rdmaCount > 0) {
        return L"RDMA: " + std::to_wstring(rdmaCount) + L" adaptateur(s)";
    }

    return L"RDMA: Non détecté";
}

// Auditer le cluster via PowerShell
void AuditClusterPowerShell() {
    LogMessage(L"Début de l'audit via PowerShell");

    // 1. Get-Cluster
    UpdateStatusBar(L"Récupération des informations cluster...");
    std::wstring clusterOutput = ExecutePowerShellCommand(L"Get-Cluster | Format-List");
    if (clusterOutput.empty()) {
        LogMessage(L"Erreur: Impossible d'obtenir les informations du cluster");
        MessageBoxW(g_hMainWindow,
                    L"Impossible d'accéder au cluster.\n\n"
                    L"Vérifiez que:\n"
                    L"1. Vous êtes sur un nœud de cluster\n"
                    L"2. Le service Cluster est démarré\n"
                    L"3. Vous avez les privilèges administrateur",
                    L"Erreur", MB_OK | MB_ICONERROR);
        return;
    }

    ParseClusterInfo(clusterOutput);

    // 2. Get-ClusterNode
    UpdateStatusBar(L"Énumération des nœuds...");
    std::wstring nodesOutput = ExecutePowerShellCommand(L"Get-ClusterNode | Format-Table Name, State -AutoSize");
    auto nodeNames = ParseClusterNodes(nodesOutput);

    if (nodeNames.empty()) {
        LogMessage(L"Aucun nœud détecté");
        MessageBoxW(g_hMainWindow, L"Aucun nœud de cluster détecté.", L"Information", MB_OK | MB_ICONINFORMATION);
        return;
    }

    // 3. Get-ClusterSharedVolume
    UpdateStatusBar(L"Vérification des CSV...");
    std::wstring csvOutput = ExecutePowerShellCommand(L"Get-ClusterSharedVolume | Format-List");
    std::wstring csvInfo = ParseCSVInfo(csvOutput);

    // 4. Get-ClusterQuorum
    UpdateStatusBar(L"Vérification du quorum...");
    std::wstring quorumOutput = ExecutePowerShellCommand(L"Get-ClusterQuorum | Format-List");
    std::wstring witnessInfo = ParseQuorumInfo(quorumOutput);

    // 5. Santé S2D
    UpdateStatusBar(L"Vérification de la santé S2D...");
    std::wstring s2dHealth = CheckS2DHealth();

    // 6. Alertes S2D
    UpdateStatusBar(L"Recherche d'alertes...");
    std::wstring s2dAlerts = CheckS2DAlerts();

    // 7. RDMA
    std::wstring rdmaInfo = CheckRDMA();

    // Créer les entrées pour chaque nœud
    {
        std::lock_guard<std::mutex> lock(g_nodesMutex);
        g_nodes.clear();

        for (const auto& nodeName : nodeNames) {
            ClusterNode node;
            node.name = nodeName;

            // État du nœud
            if (nodesOutput.find(nodeName + L" ") != std::wstring::npos) {
                if (nodesOutput.find(L"Up", nodesOutput.find(nodeName)) != std::wstring::npos) {
                    node.state = L"En ligne";
                } else if (nodesOutput.find(L"Down", nodesOutput.find(nodeName)) != std::wstring::npos) {
                    node.state = L"Hors ligne";
                } else {
                    node.state = L"Inconnu";
                }
            } else {
                node.state = L"Inconnu";
            }

            node.csv = csvInfo;
            node.witness = witnessInfo;
            node.s2dHealth = s2dHealth;
            node.alerts = s2dAlerts;

            // Ajouter info RDMA dans les alertes si pertinent
            if (rdmaInfo.find(L"Non détecté") != std::wstring::npos) {
                if (!node.alerts.empty() && node.alerts != L"Aucune") {
                    node.alerts += L" " + rdmaInfo;
                }
            }

            g_nodes.push_back(node);
        }
    }

    // Ajouter à la ListView
    for (const auto& node : g_nodes) {
        LVITEMW lvi = {};
        lvi.mask = LVIF_TEXT;

        lvi.iItem = ListView_GetItemCount(g_hListView);
        lvi.iSubItem = 0;
        lvi.pszText = const_cast<LPWSTR>(node.name.c_str());
        int index = ListView_InsertItem(g_hListView, &lvi);

        ListView_SetItemText(g_hListView, index, 1, const_cast<LPWSTR>(node.state.c_str()));
        ListView_SetItemText(g_hListView, index, 2, const_cast<LPWSTR>(node.csv.c_str()));
        ListView_SetItemText(g_hListView, index, 3, const_cast<LPWSTR>(node.witness.c_str()));
        ListView_SetItemText(g_hListView, index, 4, const_cast<LPWSTR>(node.s2dHealth.c_str()));
        ListView_SetItemText(g_hListView, index, 5, const_cast<LPWSTR>(node.alerts.c_str()));
    }

    LogMessage(L"Audit terminé: " + std::to_wstring(g_nodes.size()) + L" nœud(s)");
    UpdateStatusBar(L"Audit terminé - Cluster: " + g_clusterName + L" - " +
                   std::to_wstring(g_nodes.size()) + L" nœud(s)");
}

// Auditer le cluster (thread)
void AuditCluster() {
    if (g_auditing) return;
    g_auditing = true;

    EnableWindow(GetDlgItem(g_hMainWindow, ID_BTN_AUDIT), FALSE);
    UpdateStatusBar(L"Audit en cours...");

    ListView_DeleteAllItems(g_hListView);

    std::thread([&]() {
        AuditClusterPowerShell();

        g_auditing = false;
        PostMessageW(g_hMainWindow, WM_USER + 1, 0, 0);
    }).detach();
}

// Tester la connectivité des nœuds
void TestNodeConnectivity() {
    if (g_nodes.empty()) {
        MessageBoxW(g_hMainWindow,
                    L"Aucun nœud à tester.\nVeuillez d'abord effectuer un audit.",
                    L"Information", MB_OK | MB_ICONINFORMATION);
        return;
    }

    UpdateStatusBar(L"Test de connectivité en cours...");

    std::wstring results = L"Test de connectivité des nœuds:\n\n";

    for (const auto& node : g_nodes) {
        std::wstring cmd = L"Test-Connection -ComputerName " + node.name + L" -Count 1 -Quiet";
        std::wstring output = ExecutePowerShellCommand(cmd);

        if (output.find(L"True") != std::wstring::npos) {
            results += node.name + L": OK\n";
            LogMessage(L"Connectivité OK: " + node.name);
        } else {
            results += node.name + L": ÉCHEC\n";
            LogMessage(L"Connectivité ÉCHEC: " + node.name);
        }
    }

    MessageBoxW(g_hMainWindow, results.c_str(), L"Résultats de connectivité", MB_OK | MB_ICONINFORMATION);
    UpdateStatusBar(L"Test de connectivité terminé");
}

// Exporter vers CSV
void ExportToCSV() {
    wchar_t fileName[MAX_PATH] = L"ClusterS2D_Audit.csv";

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hMainWindow;
    ofn.lpstrFilter = L"Fichiers CSV (*.csv)\0*.csv\0Tous les fichiers (*.*)\0*.*\0";
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_OVERWRITEPROMPT;
    ofn.lpstrDefExt = L"csv";

    if (!GetSaveFileNameW(&ofn)) return;

    std::wofstream file(fileName, std::ios::binary);
    if (!file.is_open()) {
        MessageBoxW(g_hMainWindow, L"Impossible de créer le fichier d'export.",
                    L"Erreur", MB_OK | MB_ICONERROR);
        return;
    }

    // BOM UTF-8
    unsigned char bom[] = { 0xEF, 0xBB, 0xBF };
    file.write(reinterpret_cast<wchar_t*>(bom), sizeof(bom) / sizeof(wchar_t));

    // En-tête
    file << L"Cluster: " << g_clusterName << L"\n\n";
    file << L"Nœud,État,CSV,Témoin,SantéS2D,Alertes\n";

    // Données
    std::lock_guard<std::mutex> lock(g_nodesMutex);
    for (const auto& node : g_nodes) {
        file << node.name << L","
             << node.state << L","
             << node.csv << L","
             << node.witness << L","
             << node.s2dHealth << L","
             << node.alerts << L"\n";
    }

    file.close();

    LogMessage(L"Export réussi vers: " + std::wstring(fileName));
    MessageBoxW(g_hMainWindow, L"Rapport exporté avec succès!", L"Information", MB_OK | MB_ICONINFORMATION);
}

// Initialiser la ListView
void InitializeListView(HWND hWnd) {
    g_hListView = CreateWindowExW(0, WC_LISTVIEWW, L"",
                                  WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SINGLESEL,
                                  10, 10, WINDOW_WIDTH - 40, WINDOW_HEIGHT - 100,
                                  hWnd, (HMENU)ID_LISTVIEW, GetModuleHandle(nullptr), nullptr);

    ListView_SetExtendedListViewStyle(g_hListView, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

    LVCOLUMNW lvc = {};
    lvc.mask = LVCF_TEXT | LVCF_WIDTH;

    lvc.pszText = const_cast<LPWSTR>(L"Nœud");
    lvc.cx = 180;
    ListView_InsertColumn(g_hListView, 0, &lvc);

    lvc.pszText = const_cast<LPWSTR>(L"État");
    lvc.cx = 120;
    ListView_InsertColumn(g_hListView, 1, &lvc);

    lvc.pszText = const_cast<LPWSTR>(L"CSV");
    lvc.cx = 100;
    ListView_InsertColumn(g_hListView, 2, &lvc);

    lvc.pszText = const_cast<LPWSTR>(L"Témoin");
    lvc.cx = 160;
    ListView_InsertColumn(g_hListView, 3, &lvc);

    lvc.pszText = const_cast<LPWSTR>(L"Santé S2D");
    lvc.cx = 120;
    ListView_InsertColumn(g_hListView, 4, &lvc);

    lvc.pszText = const_cast<LPWSTR>(L"Alertes");
    lvc.cx = 460;
    ListView_InsertColumn(g_hListView, 5, &lvc);
}

// Procédure de fenêtre
LRESULT CALLBACK WindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CREATE: {
        InitializeListView(hWnd);

        int btnY = WINDOW_HEIGHT - 80;
        CreateWindowExW(0, L"BUTTON", L"Auditer Cluster",
                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                       10, btnY, 150, BUTTON_HEIGHT,
                       hWnd, (HMENU)ID_BTN_AUDIT, GetModuleHandle(nullptr), nullptr);

        CreateWindowExW(0, L"BUTTON", L"Exporter Rapport",
                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                       170, btnY, 160, BUTTON_HEIGHT,
                       hWnd, (HMENU)ID_BTN_EXPORT, GetModuleHandle(nullptr), nullptr);

        CreateWindowExW(0, L"BUTTON", L"Tester Connectivité Nœuds",
                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                       340, btnY, 200, BUTTON_HEIGHT,
                       hWnd, (HMENU)ID_BTN_TEST, GetModuleHandle(nullptr), nullptr);

        g_hStatusBar = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr,
                                       WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                                       0, 0, 0, 0,
                                       hWnd, (HMENU)ID_STATUSBAR, GetModuleHandle(nullptr), nullptr);

        UpdateStatusBar(L"Prêt - Cliquez sur 'Auditer Cluster' pour analyser la configuration S2D");
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_BTN_AUDIT:
            AuditCluster();
            break;
        case ID_BTN_EXPORT:
            ExportToCSV();
            break;
        case ID_BTN_TEST:
            TestNodeConnectivity();
            break;
        }
        return 0;

    case WM_USER + 1:
        EnableWindow(GetDlgItem(g_hMainWindow, ID_BTN_AUDIT), TRUE);
        return 0;

    case WM_SIZE:
        SendMessageW(g_hStatusBar, WM_SIZE, 0, 0);
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hWnd, uMsg, wParam, lParam);
}

// Point d'entrée
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
    InitializeLogPath();
    InitCommonControls();

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"ClusterS2DAuditorClass";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);

    RegisterClassExW(&wc);

    g_hMainWindow = CreateWindowExW(0, L"ClusterS2DAuditorClass",
                                    L"Cluster S2D Auditor - Ayi NEDJIMI Consultants",
                                    WS_OVERLAPPEDWINDOW,
                                    CW_USEDEFAULT, CW_USEDEFAULT,
                                    WINDOW_WIDTH, WINDOW_HEIGHT,
                                    nullptr, nullptr, hInstance, nullptr);

    ShowWindow(g_hMainWindow, nCmdShow);
    UpdateWindow(g_hMainWindow);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    LogMessage(L"=== Fermeture de ClusterS2DAuditor ===");
    return (int)msg.wParam;
}
