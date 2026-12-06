

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>

#define SERVER_PORT 4242
#define BUFFER_SIZE 1024

static void wait_for_usb_cdc(void)
{
#if DT_NODE_HAS_COMPAT(DT_CHOSEN(zephyr_console), zephyr_cdc_acm_uart) && \
    defined(CONFIG_UART_LINE_CTRL)
    const struct device *const console_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
    uint32_t dtr = 0U;

    if (!device_is_ready(console_dev)) {
        return;
    }

    while (!dtr) {
        int err = uart_line_ctrl_get(console_dev, UART_LINE_CTRL_DTR, &dtr);

        if (err == -ENOSYS || err == -ENOTSUP) {
            return;
        }
        k_sleep(K_MSEC(100));
    }

    /* Let CDC ACM's echo-mitigation delay finish flushing boot output before printf(). */
    k_sleep(K_MSEC(CONFIG_USBD_CDC_ACM_TX_DELAY_MS + 50));
#endif
}

static void handle_client(int client_fd)
{
    char buffer[BUFFER_SIZE];

    while (true) {
        ssize_t bytes_received = recv(client_fd, buffer, sizeof(buffer), 0);
        if (bytes_received < 0) {
            perror("recv failed");
            break;
        }
        if (bytes_received == 0) {
            /* Client closed the connection cleanly */
            break;
        }

        /* Handle partial writes */
        ssize_t total_sent = 0;
        while (total_sent < bytes_received) {
            ssize_t bytes_sent = send(client_fd,
                                      buffer + total_sent,
                                      (size_t)(bytes_received - total_sent),
                                      0);
            if (bytes_sent < 0) {
                perror("send failed");
                return;
            }
            total_sent += bytes_sent;
        }
    }
}

int main(void)
{
    int server_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server_fd < 0) {
        perror("socket failed");
        return EXIT_FAILURE;
    }

    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt(SO_REUSEADDR) failed");
        close(server_fd);
        return EXIT_FAILURE;
    }

    // struct net_if *iface = net_if_get_default();
    // net_dhcpv4_start(iface);
    
    struct sockaddr_in server_addr = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_ANY),
        .sin_port = htons(SERVER_PORT),
    };

    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind failed");
        close(server_fd);
        return EXIT_FAILURE;
    }

    if (listen(server_fd, 5) < 0) {
        perror("listen failed");
        close(server_fd);
        return EXIT_FAILURE;
    }

    wait_for_usb_cdc();
    printf("TCP Echo Server listening on port %d...\n", SERVER_PORT);

    while (true) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);

        int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd < 0) {
            perror("accept failed");
            continue;
        }

        char client_ip[INET_ADDRSTRLEN];
        if (inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip)) != NULL) {
            printf("Client connected: %s:%d\n", client_ip, ntohs(client_addr.sin_port));
        }

        handle_client(client_fd);

        printf("Client disconnected.\n");
        close(client_fd);
    }

    close(server_fd);
    return EXIT_SUCCESS;
}