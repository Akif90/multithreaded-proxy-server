#include "parse.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h>
#include <semaphore.h>
#include <wchar.h>
#include <pthread.h>

#define PORT 8080
#define MAX_CLIENTS 10

struct cache{
    char* data;
    int length;
    char* requestURL;
    struct cache* next;
};

void* handle_client(void* currentSocket){
    printf("New Connection Accepted for Handling\n");
    int *socket = currentSocket; 
    char buffer[334];
    memset(buffer, '\0', sizeof(buffer));

    int bytesReceived = recv(*socket, buffer, sizeof(buffer), 0);
    if(bytesReceived < 0){
        perror("Error while receiving the message from client\n");
        exit(EXIT_FAILURE);
    }
    char messageReceived[4096];
    int offSet = 0;
    while(bytesReceived > 0){
        strcpy(messageReceived + offSet, buffer);
        if(strstr(messageReceived, "\r\n\r\n") != NULL){
            break;
        }
        int len = strlen(buffer);
        offSet += len;
        memset(buffer, '\0', sizeof(buffer));
        bytesReceived = recv(*socket, buffer, sizeof(buffer), 0);
    }
    if(bytesReceived < 0){
        perror("Error while receiving the message from client\n");
        exit(EXIT_FAILURE);
    }

    printf("Message received from client\n");
    printf("%s\n",messageReceived);
    
    // Prepare a simple HTTP response
    const char* http_response =
        "HTTP/1.1 200 OK\r\n"
        "Server: DummyServer/1.0\r\n"
        "Content-Type: text/html; charset=utf-8\r\n"
        "Content-Length: 20\r\n"
        "Connection: close\r\n"
        "\r\n"
        "<h1>Dummy OK</h1>";
    int response_len = strlen(http_response);
    int total_sent = 0;
    while(total_sent < response_len) {
        int bytes_sent = send(*socket, http_response + total_sent, response_len - total_sent, 0);
        if(bytes_sent < 0){
            perror("Error sending response\n");
            break;
        } else {
            total_sent += bytes_sent;
        }
    }
    // Close connection after handling the request
    close(*socket);
    free(socket);
    pthread_exit(NULL);
}

int main(int argc, char *argv[]) {
    printf("It's running\n");
    int server_socket;
    struct sockaddr_in server_address, client_address;
    memset(&server_address, 0, sizeof(server_address));

    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(PORT);
    server_address.sin_addr.s_addr = INADDR_ANY;

    printf("Starting Proxy Server in PORT %d\n", PORT);
    server_socket = socket(AF_INET, SOCK_STREAM, 0);

    if (server_socket < 0) {
        perror("socket failed\n");
        exit(EXIT_FAILURE);
    }
    printf("Socket Created Successfully\n");

    if (bind(server_socket, (struct sockaddr*)&server_address, sizeof(server_address)) < 0) {
        perror("Binding Failed\n");
        exit(EXIT_FAILURE);
    }

    printf("Socket Binded Successfully\n");
    if (listen(server_socket, MAX_CLIENTS) < 0) {
        perror("Listening Failed\n");
        exit(EXIT_FAILURE);
    }

    
    while (1) {
        printf("Server is Listening for Connections...\n");
        int client_socket;
        memset(&client_address, 0, sizeof(client_address));
        int length = sizeof(client_address);
        client_socket = accept(server_socket, (struct sockaddr*)&client_address, (socklen_t *)&length);
        
        if( client_socket < 0) {
            perror("Accept Failed\n");
            close(client_socket);
            continue;
        }

        printf("New Connection Accepted\n");

        struct in_addr client_ip = client_address.sin_addr;
        char client_ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_ip, client_ip_str, INET_ADDRSTRLEN);
        if(client_ip_str == NULL) {
            perror("Failed to get client IP Address\n");
            close(client_socket);
            continue;
        }
        printf("New Connection from %s and port number : %d\n", client_ip_str, ntohs(client_address.sin_port));

        // Allocate memory for socket descriptor to avoid race condition
        int *client_socket_ptr = malloc(sizeof(int));
        *client_socket_ptr = client_socket;
        
        pthread_t thread_id;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED); // Make thread detached
        
        if(pthread_create(&thread_id, &attr, handle_client, (void*)client_socket_ptr) != 0) {
            perror("Failed to create thread\n");
            free(client_socket_ptr);
            close(client_socket);
            continue;   
        }
        
        pthread_attr_destroy(&attr);
    }

    close(server_socket);
}