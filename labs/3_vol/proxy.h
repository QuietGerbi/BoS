#ifndef PROXY_H
#define PROXY_H

#include <stddef.h>
#include <netinet/in.h>

typedef struct http_request_t {
    char host[256];
    char port[6];
    char path[2048];
} http_request_t;

// Net
int create_server(int port);
void run_server(void);
void handle_client(int client_sock, struct sockaddr_in client_addr);
int create_connection(char *host, char *port);

// HTTP 1.0
int read_header(int fd, char *buf, size_t size);
int parse_request(char *header, http_request_t *request);

// forwarding function
int forward_header(int remote_sock, const http_request_t *request);

void *download_thread(void *arg);
int send_all(int fd, const char *data, size_t size);

#endif
