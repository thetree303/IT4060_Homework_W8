#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <poll.h>

#define MAX_CLIENT 10
#define SERVER_PORT 8000
#define BUFFER_SIZE 1024
#define DB_FILE "db.txt"

typedef struct {
    int fd;
    int authenticated;
} Client;

int check_login(char* user, char* pass) {
    FILE *f = fopen(DB_FILE, "r");
    if (f == NULL) {
        perror("Could not open database file");
        return 0;
    }
    char db_user[64], db_pass[64];
    while (fscanf(f, "%s %s", db_user, db_pass) != EOF) {
        if (strcmp(user, db_user) == 0 && strcmp(pass, db_pass) == 0) {
            fclose(f);
            return 1;
        }
    }
    fclose(f);
    return 0;
}

void send_file_content(int client_fd, char *filename) {
    FILE *f = fopen(filename, "r");
    if (f == NULL) {
        send(client_fd, "ERROR: Could not read command output.\n", 38, 0);
        return;
    }
    char file_buf[BUFFER_SIZE];
    while (fgets(file_buf, sizeof(file_buf), f) != NULL) {
        send(client_fd, file_buf, strlen(file_buf), 0);
    }
    fclose(f);
}

int main() {
    // Khoi tao danh sach client
    Client clients[MAX_CLIENT];
    struct pollfd fds[MAX_CLIENT];

    for (int i = 0; i < MAX_CLIENT; i++) {
        clients[i].fd = -1;
        clients[i].authenticated = 0;
        fds[i].fd = -1;
        fds[i].events = POLLIN;
    }

    // Tao socket
    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1) {
        perror("socket() failed");
        return 1;
    }

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(SERVER_PORT);

    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind() failed");
        close(listener);
        return 1;
    }

    if (listen(listener, 5)) {
        perror("listen() failed");
        close(listener);
        return 1;
    }

    if (listen(listener, 5)) {
        perror("listen() failed");
        close(listener);
        return 1;
    }

    printf("Telnet Server listening on port %d\n", SERVER_PORT);

    int nfds = 1;

    fds[0].fd = listener;
    clients[0].fd = listener;

    char buf[BUFFER_SIZE];

    while (1) {
        int ret = poll(fds, nfds, -1);
        if (ret < 0) {
            perror("poll() failed");
            break;
        }

        if (fds[0].revents & POLLIN) {
            int client = accept(listener, NULL, NULL);

            if (nfds < MAX_CLIENT) {
                printf("New client connected: %d\n", client);
                fds[nfds].fd = client;
                clients[nfds].fd = client;
                clients[nfds].authenticated = 0;
                nfds++;
                send(client, "Login (user pass): ", 20, 0);
            } else {
                close(client);
            }
        }

        // Xu ly du lieu tu client
        for (int i = 1; i < MAX_CLIENT; i++) {
            if (fds[i].fd > 0 && (fds[i].revents & POLLIN)) {
                int n = recv(fds[i].fd, buf, sizeof(buf), 0);
                if (n <= 0) {
                    close(fds[i].fd);
                    fds[i].fd = -1;
                } else {
                    buf[n] = '\0';
                    buf[strcspn(buf, "\r\n")] = 0;

                    if (!clients[i].authenticated) {
                        // Kiem tra dang nhap
                        char user[64], pass[64];
                        if (sscanf(buf, "%s %s", user, pass) == 2) {
                            if (check_login(user, pass)) {
                                clients[i].authenticated = 1;
                                send(fds[i].fd, "Login Success! Enter command: ", 31, 0);
                                printf("New client connected: %d\n", clients[i].fd);
                            } else {
                                send(fds[i].fd , "Login Failed! Try again: ", 25, 0);
                            }
                        } else {
                            send(fds[i].fd , "Invalid format! Try again: ", 27, 0);
                        }
                    } else {
                        // Thuc thi lenh, gui ket qua
                        char cmd[BUFFER_SIZE + 20];
                        sprintf(cmd, "%s > out.txt", buf);
                        system(cmd);
                        send_file_content(fds[i].fd, "out.txt");
  
                        // Dong ket noi
                        close(fds[i].fd);
                        clients[i].fd = -1;
                        clients[i].authenticated = 0;
                        printf("Client disconnected: %d\n", fds[i].fd);
                    }
                }
            }
        }
    }
    return 0;
}