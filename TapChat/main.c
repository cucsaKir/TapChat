#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "ws2_32.lib")

#define PORT        9000
#define BUF_SIZE    1024
#define SERVER_IP   "10.0.0.1"

// Эта структура передаётся в поток приёма сообщений
typedef struct {
    SOCKET sock;
    BOOL   running;
} RecvContext;

// Поток: читает сообщения из сети и печатает их
DWORD WINAPI recv_thread(LPVOID param) {
    RecvContext* ctx = (RecvContext*)param;
    char buf[BUF_SIZE];
    int  bytes;

    while (ctx->running) {
        memset(buf, 0, BUF_SIZE);
        bytes = recv(ctx->sock, buf, BUF_SIZE - 1, 0);

        if (bytes <= 0) {
            // 0 = собеседник закрыл соединение
            // -1 = ошибка сети
            printf("\n[!] Соединение разорвано.\n");
            ctx->running = FALSE;
            break;
        }

        // Печатаем полученное сообщение
        printf("\r[Собеседник]: %s\n> ", buf);
    }

    return 0;
}

// Режим сервера: ждём подключения
SOCKET start_server(void) {
    SOCKET listen_sock, client_sock;
    struct sockaddr_in addr, client_addr;
    int client_len = sizeof(client_addr);

    listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listen_sock == INVALID_SOCKET) {
        fprintf(stderr, "[-] Ошибка создания сокета: %d\n", WSAGetLastError());
        return INVALID_SOCKET;
    }

    // Разрешаем переиспользование адреса
    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    inet_pton(AF_INET, SERVER_IP, &addr.sin_addr);

    if (bind(listen_sock, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        fprintf(stderr, "[-] Ошибка bind: %d\n", WSAGetLastError());
        fprintf(stderr, "    Убедитесь что TapBridge запущен и адрес 10.0.0.1 активен\n");
        closesocket(listen_sock);
        return INVALID_SOCKET;
    }

    if (listen(listen_sock, 1) == SOCKET_ERROR) {
        fprintf(stderr, "[-] Ошибка listen: %d\n", WSAGetLastError());
        closesocket(listen_sock);
        return INVALID_SOCKET;
    }

    printf("[*] Сервер запущен на %s:%d\n", SERVER_IP, PORT);
    printf("[*] Ожидаем подключения...\n");

    // Блокируемся здесь пока клиент не подключится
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

// Режим клиента: подключаемся к серверу
SOCKET start_client(void) {
    SOCKET sock;
    struct sockaddr_in addr;

    sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        fprintf(stderr, "[-] Ошибка создания сокета: %d\n", WSAGetLastError());
        return INVALID_SOCKET;
    }

    // Привязываем клиента к адресу 10.0.0.2
    struct sockaddr_in local_addr;
    memset(&local_addr, 0, sizeof(local_addr));
    local_addr.sin_family = AF_INET;
    local_addr.sin_port = 0;
    inet_pton(AF_INET, "10.0.0.2", &local_addr.sin_addr);

    if (bind(sock, (struct sockaddr*)&local_addr, sizeof(local_addr)) == SOCKET_ERROR) {
        fprintf(stderr, "[-] Ошибка bind клиента: %d\n", WSAGetLastError());
        fprintf(stderr, "    Убедитесь что TapBridge запущен и адрес 10.0.0.2 активен\n");
        closesocket(sock);
        return INVALID_SOCKET;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    inet_pton(AF_INET, SERVER_IP, &addr.sin_addr);

    printf("[*] Подключаемся к %s:%d...\n", SERVER_IP, PORT);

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

    // Проверяем аргумент запуска
    if (argc < 2) {
        printf("Использование:\n");
        printf("  chat.exe server   — запустить как сервер (10.0.0.1)\n");
        printf("  chat.exe client   — запустить как клиент (10.0.0.2)\n");
        system("pause");
        return 1;
    }

    // Инициализация Winsock — обязательный шаг перед любой работой с сокетами
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "[-] Ошибка WSAStartup: %d\n", WSAGetLastError());
        return 1;
    }

    SOCKET sock = INVALID_SOCKET;

    if (strcmp(argv[1], "server") == 0) {
        printf("=== TAP Chat — Сервер ===\n\n");
        sock = start_server();
    }
    else if (strcmp(argv[1], "client") == 0) {
        printf("=== TAP Chat — Клиент ===\n\n");
        sock = start_client();
    }
    else {
        fprintf(stderr, "[-] Неизвестная роль: %s\n", argv[1]);
        WSACleanup();
        return 1;
    }

    if (sock == INVALID_SOCKET) {
        WSACleanup();
        system("pause");
        return 1;
    }

    // Запускаем поток приёма сообщений
    RecvContext ctx = { sock, TRUE };
    HANDLE thread = CreateThread(NULL, 0, recv_thread, &ctx, 0, NULL);

    printf("--- Чат готов! Введите сообщение и нажмите Enter. Ctrl+C для выхода ---\n\n");

    char input[BUF_SIZE];

    // Главный поток: читаем ввод и отправляем
    while (ctx.running) {
        printf("> ");
        fflush(stdout);

        if (fgets(input, BUF_SIZE, stdin) == NULL) break;

        // Убираем символ новой строки в конце
        input[strcspn(input, "\n")] = '\0';

        if (strlen(input) == 0) continue;

        if (strcmp(input, "/exit") == 0) {
            printf("[*] Выход...\n");
            break;
        }

        int result = send(sock, input, (int)strlen(input), 0);
        if (result == SOCKET_ERROR) {
            fprintf(stderr, "[-] Ошибка отправки: %d\n", WSAGetLastError());
            break;
        }
    }

    // Завершение
    ctx.running = FALSE;
    closesocket(sock);
    WaitForSingleObject(thread, 2000);
    CloseHandle(thread);
    WSACleanup();

    printf("[+] Соединение закрыто.\n");
    system("pause");
    return 0;
}