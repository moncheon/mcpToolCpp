/**
 * @file Transport.h
 * @brief MCP Transport Layer
 *
 * Provides different transport mechanisms:
 * - STDIO (for local CLI tools)
 * - TCP (for network connections)
 * - WebSocket (optional)
 */

#pragma once

#include "mcp/Config.h"

#if MCP_ENABLED

#include "mcp/Types.h"
#include "mcp/Json.h"
#include <string>
#include <memory>
#include <functional>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <queue>
#include <condition_variable>

// Platform-specific includes
#if MCP_PLATFORM_WINDOWS
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "Ws2_32.lib")
    using SocketType = SOCKET;
    #define INVALID_SOCKET_VALUE INVALID_SOCKET
    #define SOCKET_ERROR_VALUE SOCKET_ERROR
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <fcntl.h>
    #include <poll.h>
    #include <netdb.h>
    using SocketType = int;
    #define INVALID_SOCKET_VALUE (-1)
    #define SOCKET_ERROR_VALUE (-1)
    #define closesocket close
#endif

#include <cstring>

namespace mcp {

// =============================================================================
// Transport Interface
// =============================================================================

/**
 * @brief Callback for received messages
 */
using MessageHandler = std::function<void(const std::string& message, std::function<void(const std::string&)> respond)>;

/**
 * @brief Abstract base class for transports
 */
class MCP_API ITransport {
public:
    virtual ~ITransport() = default;

    /**
     * @brief Start the transport
     */
    virtual bool start() = 0;

    /**
     * @brief Stop the transport
     */
    virtual void stop() = 0;

    /**
     * @brief Check if running
     */
    virtual bool isRunning() const = 0;

    /**
     * @brief Set message handler
     */
    virtual void setMessageHandler(MessageHandler handler) = 0;

    /**
     * @brief Send a message (for client mode)
     */
    virtual void send(const std::string& message) = 0;
};

// =============================================================================
// STDIO Transport
// =============================================================================

/**
 * @brief Transport using standard input/output
 *
 * Useful for local CLI tools and debugging.
 * Messages are newline-delimited JSON.
 */
class MCP_API StdioTransport : public ITransport {
public:
    StdioTransport() : running_(false) {}

    ~StdioTransport() override {
        stop();
    }

    bool start() override {
        if (running_) return true;
        running_ = true;

        readThread_ = std::thread([this]() {
            std::string line;
            while (running_ && std::getline(std::cin, line)) {
                if (line.empty()) continue;
                if (handler_) {
                    handler_(line, [](const std::string& response) {
                        std::cout << response << std::endl;
                    });
                }
            }
        });

        return true;
    }

    void stop() override {
        running_ = false;
        if (readThread_.joinable()) {
            readThread_.join();
        }
    }

    bool isRunning() const override { return running_; }

    void setMessageHandler(MessageHandler handler) override {
        handler_ = std::move(handler);
    }

    void send(const std::string& message) override {
        std::cout << message << std::endl;
    }

private:
    std::atomic<bool> running_;
    std::thread readThread_;
    MessageHandler handler_;
};

// =============================================================================
// TCP Transport
// =============================================================================

/**
 * @brief TCP Server Transport
 *
 * Accepts multiple client connections.
 * Messages are length-prefixed JSON.
 */
class MCP_API TcpTransport : public ITransport {
public:
    explicit TcpTransport(int port = MCP_DEFAULT_PORT)
        : port_(port)
        , serverSocket_(INVALID_SOCKET_VALUE)
        , running_(false) {}

    ~TcpTransport() override {
        stop();
    }

    bool start() override {
        if (running_) return true;

#if MCP_PLATFORM_WINDOWS
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            return false;
        }
#endif

        serverSocket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (serverSocket_ == INVALID_SOCKET_VALUE) {
            return false;
        }

        // Allow address reuse
        int opt = 1;
#if MCP_PLATFORM_WINDOWS
        setsockopt(serverSocket_, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
#else
        setsockopt(serverSocket_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_port = htons(static_cast<uint16_t>(port_));

        if (bind(serverSocket_, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR_VALUE) {
            closesocket(serverSocket_);
            serverSocket_ = INVALID_SOCKET_VALUE;
            return false;
        }

        if (listen(serverSocket_, MCP_MAX_CONNECTIONS) == SOCKET_ERROR_VALUE) {
            closesocket(serverSocket_);
            serverSocket_ = INVALID_SOCKET_VALUE;
            return false;
        }

        running_ = true;
        acceptThread_ = std::thread(&TcpTransport::acceptLoop, this);

        return true;
    }

    void stop() override {
        running_ = false;

        if (serverSocket_ != INVALID_SOCKET_VALUE) {
            closesocket(serverSocket_);
            serverSocket_ = INVALID_SOCKET_VALUE;
        }

        if (acceptThread_.joinable()) {
            acceptThread_.join();
        }

        // Close all client connections
        std::lock_guard<std::mutex> lock(clientsMutex_);
        for (auto& client : clients_) {
            if (client.socket != INVALID_SOCKET_VALUE) {
                closesocket(client.socket);
            }
            if (client.thread.joinable()) {
                client.thread.join();
            }
        }
        clients_.clear();

#if MCP_PLATFORM_WINDOWS
        WSACleanup();
#endif
    }

    bool isRunning() const override { return running_; }

    void setMessageHandler(MessageHandler handler) override {
        handler_ = std::move(handler);
    }

    void send(const std::string& message) override {
        broadcast(message);
    }

    void broadcast(const std::string& message) {
        std::lock_guard<std::mutex> lock(clientsMutex_);
        for (auto& client : clients_) {
            sendToClient(client.socket, message);
        }
    }

    int getPort() const { return port_; }

private:
    struct ClientInfo {
        SocketType socket;
        std::thread thread;
        std::atomic<bool> active;

        ClientInfo(SocketType s) : socket(s), active(true) {}
        ClientInfo(ClientInfo&& other) noexcept
            : socket(other.socket)
            , thread(std::move(other.thread))
            , active(other.active.load()) {
            other.socket = INVALID_SOCKET_VALUE;
        }
    };

    void acceptLoop() {
        while (running_) {
            sockaddr_in clientAddr{};
            socklen_t clientLen = sizeof(clientAddr);

            SocketType clientSocket = accept(serverSocket_,
                                             (sockaddr*)&clientAddr,
                                             &clientLen);

            if (clientSocket == INVALID_SOCKET_VALUE) {
                if (running_) {
                    // Accept error, but we're still running
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
                continue;
            }

            std::lock_guard<std::mutex> lock(clientsMutex_);
            clients_.emplace_back(clientSocket);
            auto& client = clients_.back();
            client.thread = std::thread(&TcpTransport::clientLoop, this, &client);
        }
    }

    void clientLoop(ClientInfo* client) {
        std::vector<char> buffer(MCP_BUFFER_SIZE);
        std::string messageBuffer;

        while (running_ && client->active) {
            int received = recv(client->socket, buffer.data(),
                               static_cast<int>(buffer.size()), 0);

            if (received <= 0) {
                break;
            }

            messageBuffer.append(buffer.data(), received);

            // Process complete messages (length-prefixed or newline-delimited)
            processMessages(messageBuffer, client->socket);
        }

        closesocket(client->socket);
        client->socket = INVALID_SOCKET_VALUE;
        client->active = false;
    }

    void processMessages(std::string& buffer, SocketType clientSocket) {
        // Try to parse as newline-delimited JSON first
        size_t pos;
        while ((pos = buffer.find('\n')) != std::string::npos) {
            std::string message = buffer.substr(0, pos);
            buffer.erase(0, pos + 1);

            if (!message.empty() && handler_) {
                handler_(message, [this, clientSocket](const std::string& response) {
                    sendToClient(clientSocket, response + "\n");
                });
            }
        }
    }

    void sendToClient(SocketType socket, const std::string& message) {
        if (socket == INVALID_SOCKET_VALUE) return;

        size_t totalSent = 0;
        while (totalSent < message.size()) {
            int sent = ::send(socket,
                             message.data() + totalSent,
                             static_cast<int>(message.size() - totalSent),
                             0);
            if (sent <= 0) break;
            totalSent += sent;
        }
    }

    int port_;
    SocketType serverSocket_;
    std::atomic<bool> running_;
    std::thread acceptThread_;
    std::vector<ClientInfo> clients_;
    std::mutex clientsMutex_;
    MessageHandler handler_;
};

// =============================================================================
// TCP Client Transport
// =============================================================================

/**
 * @brief TCP Client Transport for connecting to remote MCP servers
 */
class MCP_API TcpClientTransport : public ITransport {
public:
    TcpClientTransport(const std::string& host, int port)
        : host_(host)
        , port_(port)
        , socket_(INVALID_SOCKET_VALUE)
        , running_(false) {}

    ~TcpClientTransport() override {
        stop();
    }

    bool start() override {
        if (running_) return true;

#if MCP_PLATFORM_WINDOWS
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            return false;
        }
#endif

        socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (socket_ == INVALID_SOCKET_VALUE) {
            return false;
        }

        struct hostent* he = gethostbyname(host_.c_str());
        if (!he) {
            closesocket(socket_);
            socket_ = INVALID_SOCKET_VALUE;
            return false;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        std::memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);
        addr.sin_port = htons(static_cast<uint16_t>(port_));

        if (connect(socket_, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR_VALUE) {
            closesocket(socket_);
            socket_ = INVALID_SOCKET_VALUE;
            return false;
        }

        running_ = true;
        readThread_ = std::thread(&TcpClientTransport::readLoop, this);

        return true;
    }

    void stop() override {
        running_ = false;

        if (socket_ != INVALID_SOCKET_VALUE) {
            closesocket(socket_);
            socket_ = INVALID_SOCKET_VALUE;
        }

        if (readThread_.joinable()) {
            readThread_.join();
        }

#if MCP_PLATFORM_WINDOWS
        WSACleanup();
#endif
    }

    bool isRunning() const override { return running_; }

    void setMessageHandler(MessageHandler handler) override {
        handler_ = std::move(handler);
    }

    void send(const std::string& message) override {
        if (socket_ == INVALID_SOCKET_VALUE) return;

        std::string msg = message + "\n";
        size_t totalSent = 0;
        while (totalSent < msg.size()) {
            int sent = ::send(socket_,
                             msg.data() + totalSent,
                             static_cast<int>(msg.size() - totalSent),
                             0);
            if (sent <= 0) break;
            totalSent += sent;
        }
    }

private:
    void readLoop() {
        std::vector<char> buffer(MCP_BUFFER_SIZE);
        std::string messageBuffer;

        while (running_) {
            int received = recv(socket_, buffer.data(),
                               static_cast<int>(buffer.size()), 0);

            if (received <= 0) {
                break;
            }

            messageBuffer.append(buffer.data(), received);

            // Process complete messages
            size_t pos;
            while ((pos = messageBuffer.find('\n')) != std::string::npos) {
                std::string message = messageBuffer.substr(0, pos);
                messageBuffer.erase(0, pos + 1);

                if (!message.empty() && handler_) {
                    handler_(message, [](const std::string&) {});
                }
            }
        }
    }

    std::string host_;
    int port_;
    SocketType socket_;
    std::atomic<bool> running_;
    std::thread readThread_;
    MessageHandler handler_;
};

// =============================================================================
// Transport Factory
// =============================================================================

/**
 * @brief Factory for creating transports
 */
class MCP_API TransportFactory {
public:
    enum class Type {
        Stdio,
        TcpServer,
        TcpClient
    };

    static std::unique_ptr<ITransport> create(Type type, int port = MCP_DEFAULT_PORT,
                                              const std::string& host = "127.0.0.1") {
        switch (type) {
            case Type::Stdio:
                return std::make_unique<StdioTransport>();
            case Type::TcpServer:
                return std::make_unique<TcpTransport>(port);
            case Type::TcpClient:
                return std::make_unique<TcpClientTransport>(host, port);
        }
        return nullptr;
    }
};

} // namespace mcp

#endif // MCP_ENABLED
