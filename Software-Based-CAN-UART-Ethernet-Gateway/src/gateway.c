#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <linux/can.h>
#include <linux/can/raw.h>

#define PORT 8080
#define BUF_SIZE 1024

// ===================== CAN SETUP =====================
int setup_can_socket()
{
    int s;
    struct sockaddr_can addr;
    struct ifreq ifr;

    s = socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (s < 0) {
        perror("CAN socket");
        exit(1);
    }

    strcpy(ifr.ifr_name, "vcan0");
    ioctl(s, SIOCGIFINDEX, &ifr);

    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;

    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("CAN bind");
        close(s);
        exit(1);
    }

    return s;
}

// ===================== TCP SERVER =====================
int setup_server()
{
    int server_fd;
    struct sockaddr_in addr;

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        exit(1);
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        exit(1);
    }

    if (listen(server_fd, 1) < 0) {
        perror("listen");
        exit(1);
    }

    return server_fd;
}

// ===================== CAN → TCP =====================
void handle_can_to_tcp(int can_fd, int client_fd)
{
    struct can_frame frame;
    int n = read(can_fd, &frame, sizeof(frame));

    if (n <= 0) return;

    char buffer[BUF_SIZE];
    int offset = 0;

    offset += sprintf(buffer, "%03X#", frame.can_id);

    for (int i = 0; i < frame.can_dlc; i++) {
        offset += sprintf(buffer + offset, "%02X", frame.data[i]);
    }

    buffer[offset++] = '\n';  // delimiter
    buffer[offset] = '\0';

    printf("CAN->TCP: %s", buffer);

    if (client_fd != -1) {
        send(client_fd, buffer, offset, 0);
    }
}

// ===================== TCP → CAN =====================
void handle_tcp_to_can(int client_fd, int can_fd)
{
    char buffer[BUF_SIZE];

    ssize_t n = read(client_fd, buffer, sizeof(buffer) - 1);

    if (n <= 0) {
        printf("Client disconnected\n");
        close(client_fd);
        return;
    }

    buffer[n] = '\0';

    // Process line by line
    char *line = strtok(buffer, "\n");

    while (line != NULL) {

        if (strchr(line, '#') == NULL) {
            printf("Invalid format: %s\n", line);
            line = strtok(NULL, "\n");
            continue;
        }

        unsigned int id;
        char data[17] = {0};

        if (sscanf(line, "%x#%16s", &id, data) != 2) {
            printf("Parse error: %s\n", line);
            line = strtok(NULL, "\n");
            continue;
        }

        struct can_frame frame;
        frame.can_id = id;
        frame.can_dlc = strlen(data) / 2;

        for (int i = 0; i < frame.can_dlc; i++) {
            sscanf(&data[i * 2], "%2hhx", &frame.data[i]);
        }

        write(can_fd, &frame, sizeof(frame));

        printf("TCP->CAN: %s\n", line);

        line = strtok(NULL, "\n");
    }
}

// ===================== MAIN =====================
int main()
{
    int can_fd = setup_can_socket();
    int server_fd = setup_server();
    int client_fd = -1;

    printf("Gateway started...\n");

    while (1) {
        fd_set readfds;
        FD_ZERO(&readfds);

        FD_SET(can_fd, &readfds);
        FD_SET(server_fd, &readfds);

        int max_fd = (can_fd > server_fd) ? can_fd : server_fd;

        if (client_fd != -1) {
            FD_SET(client_fd, &readfds);
            if (client_fd > max_fd)
                max_fd = client_fd;
        }

        if (select(max_fd + 1, &readfds, NULL, NULL, NULL) < 0) {
            perror("select");
            break;
        }

        // New client
        if (FD_ISSET(server_fd, &readfds)) {
            client_fd = accept(server_fd, NULL, NULL);
            printf("Client connected\n");
        }

        // CAN → TCP
        if (FD_ISSET(can_fd, &readfds)) {
            handle_can_to_tcp(can_fd, client_fd);
        }

        // TCP → CAN
        if (client_fd != -1 && FD_ISSET(client_fd, &readfds)) {
            handle_tcp_to_can(client_fd, can_fd);
        }
    }

    close(can_fd);
    close(server_fd);
    return 0;
}
