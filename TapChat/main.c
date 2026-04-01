#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "ws2_32.lib")

#define PORT     9000
#define BUF_SIZE 1024

typedef struct {
    SOCKET sock;
    BOOL   running;
} RecvContext;

DWORD WINAPI recv_thread(LPVOID param) {
    RecvContext* ctx = (RecvContext*)param;
    char buf[BUF_SIZE];
    int  bytes;

    while (ctx->running) {
        memset(buf, 0, BUF_SIZE);
        bytes = recv(ctx->sock, buf, BUF_SIZE - 1, 0);

        if (bytes <= 0) {
            printf("\n[!] Соединение разорвано.\n");
            ctx->running = FALSE;
            break;
        }

        printf("\r[Собеседник]: %s\n> ", buf);
    }

    return 0;
}

SOCKET start_server(const char* server_ip) {
    SOCKET listen_sock, client_sock;
    struct sockaddr_in addr, client_addr;
    int client_len = sizeof(client_addr);

    listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listen_sock == INVALID_SOCKET) {
        fprintf(stderr, "[-] Ошибка создания сокета: %d\n", WSAGetLastError());
        return INVALID_SOCKET;
    }

    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    inet_pton(AF_INET, server_ip, &addr.sin_addr);

    if (bind(listen_sock, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        fprintf(stderr, "[-] Ошибка bind: %d\n", WSAGetLastError());
        fprintf(stderr, "    Убедитесь что TapBridge запущен и адрес %s активен\n", server_ip);
        closesocket(listen_sock);
        return INVALID_SOCKET;
    }

    if (listen(listen_sock, 1) == SOCKET_ERROR) {
        fprintf(stderr, "[-] Ошибка listen: %d\n", WSAGetLastError());
        closesocket(listen_sock);
        return INVALID_SOCKET;
    }

    printf("[*] Сервер запущен на %s:%d\n", server_ip, PORT);
    printf("[*] Ожидаем подключения...\n");

    client_sock = accept(listen_sock, (struct sockaddr*)&client_addr, &client_len);
    closesocket(listen_sock);

    if (client_sock == INVALID_SOCKET) {
        fprintf(stderr, "[-] Ошибка accept: %d\n", WSAGetLastError());
        return INVALID_SOCKET;
    }

    char client_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip));
    printf("[+] Клиент подключился: %s\n\n", client_ip);

    return client_sock;
}

SOCKET start_client(const char* server_ip, const char* client_ip) {
    SOCKET sock;

    sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        fprintf(stderr, "[-] Ошибка создания сокета: %d\n", WSAGetLastError());
        return INVALID_SOCKET;
    }

    // Привязываем клиента к своему IP адресу
    struct sockaddr_in local_addr;
    memset(&local_addr, 0, sizeof(local_addr));
    local_addr.sin_family = AF_INET;
    local_addr.sin_port = 0;
    inet_pton(AF_INET, client_ip, &local_addr.sin_addr);

    if (bind(sock, (struct sockaddr*)&local_addr, sizeof(local_addr)) == SOCKET_ERROR) {
        fprintf(stderr, "[-] Ошибка bind клиента: %d\n", WSAGetLastError());
        fprintf(stderr, "    Убедитесь что TapBridge запущен и адрес %s активен\n", client_ip);
        closesocket(sock);
        return INVALID_SOCKET;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    inet_pton(AF_INET, server_ip, &addr.sin_addr);

    printf("[*] Подключаемся к %s:%d...\n", server_ip, PORT);

    if (connect(sock, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        fprintf(stderr, "[-] Ошибка connect: %d\n", WSAGetLastError());
        fprintf(stderr, "    Убедитесь что сервер запущен\n");
        closesocket(sock);
        return INVALID_SOCKET;
    }

    printf("[+] Подключено!\n\n");
    return sock;
}

int main(int argc, char* argv[]) {
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);

    // Проверяем аргументы: нужно 3 — роль, server_ip, client_ip
    if (argc < 4) {
        printf("Использование:\n");
        printf("  TapChat.exe server <server_ip> <client_ip>\n");
        printf("  TapChat.exe client <server_ip> <client_ip>\n");
        printf("\nПример:\n");
        printf("  TapChat.exe server 10.0.0.1 10.0.0.2\n");
        printf("  TapChat.exe client 10.0.0.1 10.0.0.2\n");
        system("pause");
        return 1;
    }

    const char* role = argv[1];
    const char* server_ip = argv[2];
    const char* client_ip = argv[3];

    // Проверяем что IP адреса валидны
    struct sockaddr_in test_addr;
    if (inet_pton(AF_INET, server_ip, &test_addr.sin_addr) != 1) {
        fprintf(stderr, "[-] Неверный server_ip: %s\n", server_ip);
        return 1;
    }
    if (inet_pton(AF_INET, client_ip, &test_addr.sin_addr) != 1) {
        fprintf(stderr, "[-] Неверный client_ip: %s\n", client_ip);
        return 1;
    }

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "[-] Ошибка WSAStartup: %d\n", WSAGetLastError());
        return 1;
    }

    SOCKET sock = INVALID_SOCKET;

    if (strcmp(role, "server") == 0) {
        printf("=== TAP Chat — Сервер (%s) ===\n\n", server_ip);
        sock = start_server(server_ip);
    }
    else if (strcmp(role, "client") == 0) {
        printf("=== TAP Chat — Клиент (%s) ===\n\n", client_ip);
        sock = start_client(server_ip, client_ip);
    }
    else {
        fprintf(stderr, "[-] Неизвестная роль: %s\n", role);
        WSACleanup();
        return 1;
    }

    if (sock == INVALID_SOCKET) {
        WSACleanup();
        system("pause");
        return 1;
    }

    RecvContext ctx = { sock, TRUE };
    HANDLE thread = CreateThread(NULL, 0, recv_thread, &ctx, 0, NULL);

    printf("--- Чат готов! Введите сообщение и нажмите Enter. /exit для выхода ---\n\n");

    char input[BUF_SIZE];

    while (ctx.running) {
        printf("> ");
        fflush(stdout);

        if (fgets(input, BUF_SIZE, stdin) == NULL) break;

        input[strcspn(input, "\n")] = '\0';
        if (strlen(input) == 0) continue;
        if (strcmp(input, "/exit") == 0) break;

        if (send(sock, input, (int)strlen(input), 0) == SOCKET_ERROR) {
            fprintf(stderr, "[-] Ошибка отправки: %d\n", WSAGetLastError());
            break;
        }
    }

    ctx.running = FALSE;
    closesocket(sock);
    WaitForSingleObject(thread, 2000);
    CloseHandle(thread);
    WSACleanup();

    printf("[+] Соединение закрыто.\n");
    system("pause");
    return 0;
}