#include <iostream>
#include <sys/socket.h>
#include <cerrno>
#include <unistd.h>
#include <cstring>
#include <netinet/in.h>
#include <vector>
int main() {
    int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd < 0) {
        std::cerr << "Failed to create socket: " << strerror(errno) << '\n';
        return 1;
    }
    std::cout << "Socket created: " << sock_fd << '\n';
    int optval = 1;
    int set_result = setsockopt(sock_fd, SOL_SOCKET,SO_REUSEADDR, &optval, sizeof(optval));
    if (set_result < 0) {
        std::cerr << "Failed to set socket options: " << strerror(errno) << '\n';
        close(sock_fd);
        return 1;
    }
    std::cout << "Socket options set successfully\n";
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(6379);
    int bind_result = bind(sock_fd , reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
    if (bind_result < 0) {
        std::cerr << "Failed to bind socket: " << std::strerror(errno) << '\n';
        close(sock_fd);
        return 1;
    }
    std::cout << "Socket bound successfully\n";
    int listen_result = listen(sock_fd, 128);
    if (listen_result < 0) {
        std::cerr << "Failed to listen on socket: " << std::strerror(errno) << '\n';
        close(sock_fd);
        return 1;
    }
    std::cout << "Socket listening successfully\n";
    int client_fd = accept(sock_fd, nullptr, nullptr);
    if (client_fd < 0) {
        std::cerr << "Failed to accept connection: " << std::strerror(errno) << '\n';
        close(sock_fd);
        return 1;
    }
    std::cout << "Client connected: " << client_fd << '\n';
    std::cout << "Waiting for data from client...\n";
    std::vector<char> buffer(1024);
    ssize_t bytes_recv = recv(client_fd, buffer.data(), buffer.size(), 0);
    if (bytes_recv < 0) {
        std::cerr << "Failed to receive data: " << std::strerror(errno) << '\n';
        close(client_fd);
        close(sock_fd);
        return 1;
    }
    std::cout << "Received " << bytes_recv << " bytes from client\n";
    std::cout.write(buffer.data(), bytes_recv);
    if(bytes_recv == 0) {
        std::cerr << "Client closed the connection\n";
    }else{
        int total_sent = 0;
        while (total_sent < bytes_recv) {
            ssize_t bytes_sent = send(client_fd, buffer.data()+total_sent, bytes_recv - total_sent, MSG_NOSIGNAL);
            if (bytes_sent < 0) {
                std::cerr << "Failed to send data: " << std::strerror(errno) << '\n';
                close(client_fd);
                close(sock_fd);
                return 1;  
                }
            total_sent += bytes_sent;
        }
    std::cout << "Sent " << total_sent << " bytes back to client\n";
    }
    int close_client_result = close(client_fd);
    if (close_client_result < 0) {
        std::cerr << "Failed to close client socket: " << std::strerror(errno) << '\n';
        close(sock_fd);
        return 1;
    }
    int close_result = close(sock_fd);
    if (close_result < 0) {
        std::cerr << "Failed to close socket: " << std::strerror(errno) << '\n';
        return 1;
    }
    return 0;
}