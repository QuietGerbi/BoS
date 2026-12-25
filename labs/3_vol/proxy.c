#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>
#include <pthread.h>

#include "constants.h"
#include "proxy.h"
#include "cache.h"

typedef struct {
    int sock;
    struct sockaddr_in addr;
} client_args_t;

int create_server(int port)
{
    int optval = 1;
    struct sockaddr_in server_addr = {0};
    int server_sock = socket(AF_INET, SOCK_STREAM, 0);

    if (server_sock == -1) 
    {
        perror("socket");
        return -1;
    }

    if (setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR,
                   &optval, sizeof(optval)) == -1) 
    {
        perror("setsockopt");
        close(server_sock);
        return -1;
    }

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) 
    {
        perror("bind");
        close(server_sock);
        return -1;
    }

    if (listen(server_sock, BACKLOG) == -1) 
    {
        perror("listen");
        close(server_sock);
        return -1;
    }

    return server_sock;
}

void *client_thread(void *arg)
{
    client_args_t *client = arg;

    handle_client(client->sock, client->addr);

    close(client->sock);
    free(client);

    return NULL;
}

void run_server(void)
{
    int server_sock = create_server(TARGET_PORT);
    if (server_sock == -1) 
    {
        return;
    }

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t addrlen = sizeof(client_addr);
        int client_sock = accept(server_sock, (struct sockaddr *)&client_addr, &addrlen);

        if (client_sock == -1) 
        {
            if (errno == EINTR || errno == ECONNABORTED) 
            {
                continue;
            }
            perror("accept");
            break;
        }

        client_args_t *client = malloc(sizeof(*client));

        if (!client) 
        {
            perror("malloc");
            close(client_sock);
            continue;
        }

        client->sock = client_sock;
        client->addr = client_addr;

        pthread_t thread;

        int err = pthread_create(&thread, NULL, client_thread, client);

        if (err != 0) 
        {
            fprintf(stderr, "pthread_create: %s\n", strerror(err));
            close(client_sock);
            free(client);
            continue;
        }

        pthread_detach(thread);
    }

    close(server_sock);
}

void handle_client(int client_sock, struct sockaddr_in client_addr)
{
    (void)client_addr;

    char header_buffer[BUFFER_SIZE];
    http_request_t request = {0};

    if (read_header(client_sock, header_buffer, sizeof(header_buffer)) == -1)
    {
        if (errno != EPROTO && errno != ECONNRESET) {
            perror("read_header");
        }
        return;
    }

    if (parse_request(header_buffer, &request) == -1)
    {
        const char *status = strncmp(header_buffer, "GET ", 4) == 0
                             ? "400 Bad Request" : "501 Not Implemented";
        dprintf(client_sock, "HTTP/1.0 %s\r\nContent-Length: 0\r\n\r\n", status);
        return;
    }

    cache_entry_t *entry = cache_get(&request);

    if (!entry) {
        dprintf(client_sock, "HTTP/1.0 503 Service Unavailable\r\n"
                             "Content-Length: 0\r\n\r\n");
        return;
    }

    send_cached(client_sock, entry);
    cache_release(entry);
}

int create_connection(char *host, char *port)
{
    struct addrinfo hints = {0};
    struct addrinfo *res = NULL;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    int err = getaddrinfo(host, port, &hints, &res);
    if (err != 0)
    {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(err));
        return -1;
    }

    int sock = -1;

    for (struct addrinfo *p = res; p != NULL; p = p->ai_next) 
    {
        sock = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sock == -1) 
        {
            perror("error creating remote socket");
            continue;
        }

        if (connect(sock, p->ai_addr, p->ai_addrlen) == 0) 
        {
            break;
        }

        close(sock);
        sock = -1;
    }

    freeaddrinfo(res);
    if (sock == -1) 
    {
        perror("create_connection");
    }

    return sock;
}

int read_header(int fd, char *buf, size_t size)
{
    size_t used = 0;

    while (used + 1 < size) 
    {
        ssize_t n = recv(fd, buf + used, size - used - 1, 0);
        if (n < 0 && errno == EINTR) 
        {
            continue;
        }
        if (n < 0) 
        {
            return -1;
        }
        if (n == 0) 
        {
            errno = EPROTO;
            return -1;
        }

        used += (size_t)n;
        buf[used] = '\0';
        if (strstr(buf, "\r\n\r\n")) 
        {
            return 0;
        }
    }

    errno = EMSGSIZE;
    return -1;
}

int parse_request(char *header, http_request_t *request)
{
    char *end = strstr(header, "\r\n");
    if (!end || strncmp(header, "GET ", 4) != 0) 
    {
        return -1;
    }
    *end = '\0';

    char *url = header + 4;
    char *space = strchr(url, ' '); // Ищет первое вхождение символа ' ' в url
    if (!space || strcmp(space, " HTTP/1.0") != 0 ||
        strncasecmp(url, "http://", 7) != 0) {
        return -1;
    }
    *space = '\0';

    char *host = url + 7;
    char *path = host + strcspn(host, "/?"); // Возвращает количество символов до первого '/' или '?'
    const char *prefix = (*path == '/') ? "" : "/";
    if (strpbrk(host, "\r\n\t#\\") || strlen(path) + strlen(prefix) >= sizeof(request->path))  // strpbrk — ищет первое вхождение любого символа из указанного набора
    {
        return -1;
    }
    strcpy(request->path, prefix);
    strcat(request->path, path);
    *path = '\0';

    char *port;
    if (*host == '[') 
    {
        host++;
        char *bracket = strchr(host, ']');
        if (!bracket || (bracket[1] && bracket[1] != ':')) 
        {
            return -1;
        }
        *bracket = '\0';
        port = bracket[1] ? bracket + 1 : NULL;
        struct in6_addr ip;
        if (inet_pton(AF_INET6, host, &ip) != 1) 
        {
            return -1;
        }
    } 
    else 
    {
        port = strchr(host, ':');
    }

    unsigned long number = 80;
    if (port)
    {
        *port = '\0';
        port++;
        number = strtoul(port, NULL, 10);
        if (!number || number > 65535 || strspn(port, "0123456789") != strlen(port))
        {
            return -1;
        }
    }

    if (!*host || strlen(host) >= sizeof(request->host) || strpbrk(host, "@[]"))
    {
        return -1;
    }
    strcpy(request->host, host);
    snprintf(request->port, sizeof(request->port), "%lu", number);
    return 0;
}

int send_all(int fd, const char *data, size_t size)
{
    while (size > 0) 
    {
        ssize_t n = send(fd, data, size, 0);
        if (n < 0 && errno == EINTR) 
        {
            continue;
        }
        if (n <= 0) 
        {
            return -1;
        }

        data += n;
        size -= (size_t)n;
    }

    return 0;
}

int forward_header(int remote_sock, const http_request_t *request)
{
    char header_buffer[BUFFER_SIZE];
    int ipv6 = strchr(request->host, ':') != NULL;

    int def = strcmp(request->port, "80") == 0;

    int len = snprintf(header_buffer, sizeof(header_buffer),
                    "GET %s HTTP/1.0\r\n"
                    "Host: %s%s%s%s%s\r\n"
                    "Connection: close\r\n\r\n",
                    request->path,
                    ipv6 ? "[" : "", request->host, ipv6 ? "]" : "",
                    def ? "" : ":", def ? "" : request->port);

    if (len < 0 || (size_t)len >= sizeof(header_buffer)) 
    {
        errno = EMSGSIZE;
        return -1;
    }

    return send_all(remote_sock, header_buffer, (size_t)len);
}

int receive_blocks(int fd, cache_entry_t *entry)
{
    while (1) {
        block_t *block = malloc(sizeof(*block));
        if (!block) {
            return -1;
        }

        ssize_t n;
        do 
        {
            n = recv(fd, block->data, sizeof(block->data), 0);
        }
        while (n < 0 && errno == EINTR);

        if (n <= 0) {
            free(block);
            return n == 0 ? 0 : -1;
        }

        block->size = (size_t)n;
        block->next = NULL;
        cache_append(entry, block);
    }
}

void *download_thread(void *arg)
{
    cache_entry_t *entry = arg;
    http_request_t *request = &entry->request;
    int keep = 0;

    int fd = create_connection(request->host, request->port);
    if (fd >= 0) {
        if (forward_header(fd, request) == 0) {
            keep = receive_blocks(fd, entry);
        }
        close(fd);
    }

    cache_finish(entry, keep);
    return NULL;
}
