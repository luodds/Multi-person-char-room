#include <iostream>
#include <boost/asio.hpp>
#include <thread>
#include <deque>
#include <mutex>
#include <memory>
#include <atomic>
#include <sstream>

#include "Message.h" 
#include "Constants.h"
#include "MessageDef.h"

using namespace boost::asio;
using ip::tcp;

class CClient : public std::enable_shared_from_this<CClient> {
public:
    CClient(io_context& ioc) 
        : _io_context(ioc), 
          _socket(ioc),
          _heartbeat_timer(ioc),
          _is_logged_in(false) {}

    // 连接到服务器
    void Connect(const std::string& host, short port) {
        auto endpoint = tcp::resolver(_io_context).resolve(host, std::to_string(port));
        async_connect(_socket, endpoint, [self = shared_from_this()](const boost::system::error_code& ec, const tcp::endpoint& ep) {
            if (!ec) {
                std::cout << "Successfully connected to " << ep << std::endl;
                self->DoReadHeader();
                self->StartHeartbeat();
            } else {
                std::cerr << "Connection failed: " << ec.message() << std::endl;
            }
        });
    }
    
    // 关闭连接
    void Close() {
        post(_io_context, [self = shared_from_this()]() {
            if (self->_socket.is_open()) {
                self->_heartbeat_timer.cancel();
                self->_socket.close();
                std::cout << "Connection closed." << std::endl;
            }
        });
    }

    // 发送消息
    void Send(uint16_t msg_id, const std::string& data) {
        auto msg = std::make_shared<Message>(msg_id, static_cast<uint16_t>(data.length()), data.c_str());
        post(_io_context, [self = shared_from_this(), msg]() {
            std::lock_guard<std::mutex> lock(self->_send_mutex);
            self->_send_queue.push_back(msg);
            if (self->_send_queue.size() == 1) {
                self->DoWrite();
            }
        });
    }

    bool IsLoggedIn() const { return _is_logged_in; }
    bool IsConnected() const { return _socket.is_open(); }

private:
    // --- 异步 I/O 逻辑 (与原版基本相同，但更健壮) ---
    void DoReadHeader() {
        async_read(_socket, buffer(&_recv_header, MSG_HEADER_TOTAL_LEN),
            [self = shared_from_this()](const boost::system::error_code& ec, size_t) {
                if (!ec) {
                    self->_recv_header.msg_id = ntohs(self->_recv_header.msg_id);
                    self->_recv_header.body_len = ntohs(self->_recv_header.body_len);

                    if (self->_recv_header.body_len > 0) {
                        self->DoReadBody();
                    } else {
                        self->HandleMessage();
                        self->DoReadHeader();
                    }
                } else {
                    std::cerr << "Read header failed: " << ec.message() << std::endl;
                    self->Close();
                }
            });
    }

    void DoReadBody() {
        _recv_body_buffer.resize(_recv_header.body_len);
        async_read(_socket, buffer(_recv_body_buffer.data(), _recv_header.body_len),
            [self = shared_from_this()](const boost::system::error_code& ec, size_t) {
                if (!ec) {
                    self->HandleMessage();
                    self->DoReadHeader();
                } else {
                    std::cerr << "Read body failed: " << ec.message() << std::endl;
                    self->Close();
                }
            });
    }
    
    void DoWrite() {
        if (_send_queue.empty()) return;

        auto self = shared_from_this();
        auto& msg_to_send = _send_queue.front();

        auto header_net = std::make_shared<MsgHeader>();
        header_net->msg_id = htons(msg_to_send->header.msg_id);
        header_net->body_len = htons(msg_to_send->header.body_len);

        std::vector<const_buffer> buffers;
        buffers.push_back(buffer(header_net.get(), MSG_HEADER_TOTAL_LEN));
        if (msg_to_send->header.body_len > 0) {
            buffers.push_back(buffer(msg_to_send->body.data(), msg_to_send->header.body_len));
        }
        
        async_write(_socket, buffers,
            [self, header_net, msg_to_send](const boost::system::error_code& ec, size_t) {
                if (!ec) {
                    std::lock_guard<std::mutex> lock(self->_send_mutex);
                    self->_send_queue.pop_front();
                    if (!self->_send_queue.empty()) {
                        self->DoWrite();
                    }
                } else {
                    std::cerr << "Write failed: " << ec.message() << std::endl;
                    self->Close();
                }
            });
    }
    
    // --- 心跳逻辑 ---
    void StartHeartbeat(int interval_seconds = 15) {
        _heartbeat_interval = interval_seconds;
        _heartbeat_timer.expires_after(std::chrono::seconds(_heartbeat_interval));
        _heartbeat_timer.async_wait([self = shared_from_this()](const boost::system::error_code& ec) {
            if (!ec) self->DoHeartbeat();
        });
    }

    void DoHeartbeat() {
        if (_is_logged_in) {
            Send(MSG_ID_HEARTBEAT_REQ, "");
        }
        _heartbeat_timer.expires_after(std::chrono::seconds(_heartbeat_interval));
        _heartbeat_timer.async_wait([self = shared_from_this()](const boost::system::error_code& ec) {
            if (!ec) self->DoHeartbeat();
        });
    }

    // --- 核心消息处理 ---
    void HandleMessage() {
        // 安全地打印异步消息，防止与用户输入冲突
        auto print_async = [this](const std::string& msg) {
            std::lock_guard<std::mutex> lock(_cout_mutex);
            std::cout << "\r" << msg << std::endl;
            std::cout << "> "; // 重新打印提示符
            std::cout.flush();
        };

        switch (_recv_header.msg_id) {
            case MSG_ID_LOGIN_RSP: {
                LoginResponse rsp;
                std::memcpy(&rsp, _recv_body_buffer.data(), sizeof(rsp));
                if (rsp.result == 0) {
                    _is_logged_in = true;
                    print_async("[System] Login successful!");
                } else if (rsp.result == 1) {
                    print_async("[Error] Login failed: incorrect password.");
                } else if (rsp.result == 2) {
                    print_async("[Error] Login failed: user already online.");
                }
                break;
            }
            case MSG_ID_HEARTBEAT_RSP:
                // 心跳响应通常不需要打印
                break;
            case MSG_ID_BROADCAST_CHAT_NTF: {
                BroadcastChatNotify ntf;
                std::memcpy(&ntf, _recv_body_buffer.data(), sizeof(ntf));
                ntf.sender_name[sizeof(ntf.sender_name)-1] = '\0';
                ntf.content[sizeof(ntf.content)-1] = '\0';
                print_async("[Broadcast from " + std::string(ntf.sender_name) + "]: " + std::string(ntf.content));
                break;
            }
            case MSG_ID_PRIVATE_CHAT_NTF: {
                PrivateChatNotify ntf;
                std::memcpy(&ntf, _recv_body_buffer.data(), sizeof(ntf));
                ntf.sender_name[sizeof(ntf.sender_name)-1] = '\0';
                ntf.content[sizeof(ntf.content)-1] = '\0';
                print_async("[Private from " + std::string(ntf.sender_name) + "]: " + std::string(ntf.content));
                break;
            }
            case MSG_ID_PRIVATE_CHAT_RSP: {
                PrivateChatResponse rsp;
                std::memcpy(&rsp, _recv_body_buffer.data(), sizeof(rsp));
                if (rsp.result != 0) {
                    print_async("[System] Failed to send private message: target user is offline.");
                }
                break;
            }
            case MSG_ID_GET_USER_LIST_RSP: {
                GetUserListResponse rsp;
                std::memcpy(&rsp, _recv_body_buffer.data(), sizeof(rsp));
                rsp.user_list[sizeof(rsp.user_list)-1] = '\0';
                print_async("[Online Users]: " + std::string(rsp.user_list));
                break;
            }
            case MSG_ID_USER_LOGIN_NTF: {
                UserLoginNotify ntf;
                std::memcpy(&ntf, _recv_body_buffer.data(), sizeof(ntf));
                ntf.username[sizeof(ntf.username)-1] = '\0';
                print_async("[System] User '" + std::string(ntf.username) + "' has joined the chat.");
                break;
            }
            case MSG_ID_USER_LOGOUT_NTF: {
                UserLogoutNotify ntf;
                std::memcpy(&ntf, _recv_body_buffer.data(), sizeof(ntf));
                ntf.username[sizeof(ntf.username)-1] = '\0';
                print_async("[System] User '" + std::string(ntf.username) + "' has left the chat.");
                break;
            }
            default:
                print_async("[Warning] Received unknown message ID: " + std::to_string(_recv_header.msg_id));
                break;
        }
    }

    io_context& _io_context;
    tcp::socket _socket;
    steady_timer _heartbeat_timer;
    int _heartbeat_interval;
    std::atomic<bool> _is_logged_in;

    MsgHeader _recv_header;
    std::vector<char> _recv_body_buffer;

    std::deque<MessagePtr> _send_queue;
    std::mutex _send_mutex;
    std::mutex _cout_mutex; // 用于保护 std::cout
};

void print_help() {
    std::cout << "--- Available Commands ---\n"
              << "login <username> <password> - Log in to the server\n"
              << "bcast <message>           - Send a broadcast message to all users\n"
              << "pvt <target> <message>      - Send a private message to a specific user\n"
              << "list                      - Get a list of online users\n"
              << "help                      - Show this help message\n"
              << "quit                      - Disconnect and exit\n"
              << "--------------------------" << std::endl;
}

int main() {
    try {
        io_context ioc;
        auto client = std::make_shared<CClient>(ioc);
        client->Connect("127.0.0.1", SERVER_PORT);
        std::thread t([&ioc]() { ioc.run(); });

        // 等待连接成功
        while (!client->IsConnected()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        print_help();

        std::string line;
        while (client->IsConnected()) {
            std::cout << "> ";
            if (!std::getline(std::cin, line) || line == "quit") {
                break;
            }
            
            std::istringstream iss(line);
            std::string command;
            iss >> command;

            if (command == "login") {
                std::string username, password;
                iss >> username >> password;
                if (!username.empty() && !password.empty()) {
                    LoginRequest req{};
                    strncpy_s(req.username, username.c_str(), sizeof(req.username) - 1);
                    strncpy_s(req.password, password.c_str(), sizeof(req.password) - 1);
                    client->Send(MSG_ID_LOGIN_REQ, std::string(reinterpret_cast<const char*>(&req), sizeof(req)));
                } else {
                    std::cout << "Usage: login <username> <password>" << std::endl;
                }
            } else if (command == "bcast") {
                if (!client->IsLoggedIn()) { std::cout << "You must log in first." << std::endl; continue; }
                std::string msg;
                std::getline(iss, msg);
                if (!msg.empty() && msg.front() == ' ') msg.erase(0, 1); // trim leading space
                BroadcastChatRequest req{};
                strncpy_s(req.content, msg.c_str(), sizeof(req.content) - 1);
                client->Send(MSG_ID_BROADCAST_CHAT_REQ, std::string(reinterpret_cast<const char*>(&req), sizeof(req)));
            } else if (command == "pvt") {
                if (!client->IsLoggedIn()) { std::cout << "You must log in first." << std::endl; continue; }
                std::string target, msg;
                iss >> target;
                std::getline(iss, msg);
                if (!msg.empty() && msg.front() == ' ') msg.erase(0, 1); // trim leading space
                PrivateChatRequest req{};
                strncpy_s(req.target_name, target.c_str(), sizeof(req.target_name) - 1);
                strncpy_s(req.content, msg.c_str(), sizeof(req.content) - 1);
                client->Send(MSG_ID_PRIVATE_CHAT_REQ, std::string(reinterpret_cast<const char*>(&req), sizeof(req)));
            } else if (command == "list") {
                if (!client->IsLoggedIn()) { std::cout << "You must log in first." << std::endl; continue; }
                client->Send(MSG_ID_GET_USER_LIST_REQ, "");
            } else if (command == "help") {
                print_help();
            } else if (!command.empty()){
                std::cout << "Unknown command: " << command << ". Type 'help' for a list of commands." << std::endl;
            }
        }
        
        client->Close();
        ioc.stop(); // 确保 io_context 退出
        if (t.joinable()) {
            t.join();
        }

    } catch (std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
    }

    return 0;
}