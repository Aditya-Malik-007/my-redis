#include <iostream>
#include <sys/socket.h>
#include <cerrno>
#include <unistd.h>
#include <cstring>
#include <netinet/in.h>
#include <vector>

constexpr int PORT = 6379;
constexpr int BACKLOG = 128;
constexpr size_t BUFFER_SIZE = 1024;

class Socket
{
    int sock_fd;
    void close_socket()
    {
        if (sock_fd >= 0)
        {
            int close_result = close(sock_fd);
            if (close_result < 0)
            {
                int error = errno;

                std::cerr << "Failed to close socket: "
                          << std::strerror(error) << '\n';
            }
            sock_fd = -1;
        }
    }
public:
    explicit Socket(int n) : sock_fd(n) {}
    ~Socket()
    {
        close_socket();
    }
    Socket(Socket &&other) noexcept
    {
        sock_fd = other.sock_fd;
        other.sock_fd = -1;
    }
    Socket &operator=(Socket &&other) noexcept
    {
        if (this != &other)
        {
            close_socket();
            sock_fd = other.sock_fd;
            other.sock_fd = -1;
        }
        return *this;
    }
    Socket(const Socket &) = delete;
    Socket &operator=(const Socket &) = delete;
    int get() const
    {
        return sock_fd;
    }
    bool valid() const
    {
        return sock_fd >= 0;
    }
};

// Send all bytes
bool send_all(const Socket &client, const char *data, size_t length)
{
    size_t total_sent = 0;

    while (total_sent < length)
    {
        ssize_t bytes_sent = send(
            client.get(),
            data + total_sent,
            length - total_sent,
            MSG_NOSIGNAL);

        if (bytes_sent < 0)
        {
            int error = errno;

            if (error == EINTR)
            {
                continue;
            }

            std::cerr << "Failed to send data: "
                      << std::strerror(error) << '\n';

            return false;
        }

        if (bytes_sent == 0)
        {
            std::cerr << "Send failed: no progress made\n";
            return false;
        }

        total_sent += static_cast<size_t>(bytes_sent);
    }

    return true;
}

// Handle communication with one connected client.
void handle_client(const Socket &client)
{
    std::vector<char> buffer(BUFFER_SIZE);

    while (true)
    {
        ssize_t bytes_recv = recv(
            client.get(),
            buffer.data(),
            buffer.size(),
            0);

        if (bytes_recv < 0)
        {
            int error = errno;

            if (error == EINTR)
            {
                continue;
            }

            std::cerr << "Failed to receive data: "
                      << std::strerror(error) << '\n';

            return;
        }

        if (bytes_recv == 0)
        {
            std::cout << "Client disconnected\n";
            return;
        }

        std::cout << "Received " << bytes_recv
                  << " bytes from client\n";

        std::cout.write(buffer.data(), bytes_recv);
        std::cout << '\n';

        if (!send_all(
                client,
                buffer.data(),
                static_cast<size_t>(bytes_recv)))
        {
            return;
        }

        std::cout << "Sent " << bytes_recv
                  << " bytes back to client\n";
    }
}

int main()
{
    // Step 1: Create TCP socket.
    int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    Socket server(sock_fd);
    if (!server.valid())
    {
        int error = errno;

        std::cerr << "Failed to create socket: "
                  << std::strerror(error) << '\n';

        return 1;
    }
    std::cout << "Socket created: " << server.get() << '\n';

    // Step 2: Configure socket options.
    int optval = 1;

    int set_result = setsockopt(
        server.get(),
        SOL_SOCKET,
        SO_REUSEADDR,
        &optval,
        sizeof(optval));

    if (set_result < 0)
    {
        int error = errno;

        std::cerr << "Failed to set socket options: "
                  << std::strerror(error) << '\n';
        return 1;
    }

    std::cout << "Socket options set successfully\n";

    // Step 3: Configure server address.
    sockaddr_in addr = {};

    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(PORT);

    // Step 4: Bind socket.
    int bind_result = bind(
        server.get(),
        reinterpret_cast<const sockaddr *>(&addr),
        sizeof(addr));

    if (bind_result < 0)
    {
        int error = errno;

        std::cerr << "Failed to bind socket: "
                  << std::strerror(error) << '\n';
        return 1;
    }

    std::cout << "Socket bound successfully\n";

    // Step 5: Start listening.
    if (listen(server.get(), BACKLOG) < 0)
    {
        int error = errno;

        std::cerr << "Failed to listen on socket: "
                  << std::strerror(error) << '\n';
        return 1;
    }

    std::cout << "Server listening on 127.0.0.1:"
              << PORT << '\n';

    // Step 6: Accept clients continuously.
    while (true)
    {
        std::cout << "Waiting for client...\n";

        const Socket client(accept(server.get(), nullptr, nullptr));

        if (!client.valid())
        {
            int error = errno;

            if (error == EINTR || error == ECONNABORTED)
            {
                continue;
            }

            std::cerr << "Failed to accept connection: "
                      << std::strerror(error) << '\n';

            break;
        }
        std::cout << "Client connected: "
                  << client.get() << '\n';

        // Step 7: Handle client communication.
        handle_client(client);

        std::cout << "Client session finished\n";
    }
    return 1;
}