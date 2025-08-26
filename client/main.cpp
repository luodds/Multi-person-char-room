#include <iostream>
#include <boost/asio.hpp>
#include <thread>
#include <deque>
#include <mutex>
#include <memory>
#include "Message.h" // 包含共享的消息头文件
#include "Constants.h" // 包含共享的常量头文件

using namespace boost::asio;
using ip::tcp;

class CClient : public std::enable_shared_from_this<CClient> {
public:
    CClient(io_context& ioc) 
        : _io_context(ioc), 
          _socket(ioc),
          _heartbeat_timer(ioc) {}

    // 连接到服务器
    void Connect(const std::string& host, short port) {
        auto endpoint = tcp::resolver(_io_context).resolve(host, std::to_string(port));
        async_connect(_socket, endpoint, [self = shared_from_this()](const boost::system::error_code& ec, const tcp::endpoint& ep) {
            if (!ec) {
                std::cout << "Successfully connected to " << ep << std::endl;
                self->DoReadHeader(); // 连接成功，开始读取数据
                self->StartHeartbeat(); // 启动心跳
            } else {
                std::cerr << "Connection failed: " << ec.message() << std::endl;
            }
        });
    }

    // 关闭连接
    void Close() {
        post(_io_context, [self = shared_from_this()]() {
            self->_heartbeat_timer.cancel();
            self->_socket.close();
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

private:
    // --- 心跳逻辑 ---
    void StartHeartbeat(int interval_seconds = 15) {
        _heartbeat_interval = interval_seconds;
        _heartbeat_timer.expires_after(std::chrono::seconds(_heartbeat_interval));
        _heartbeat_timer.async_wait([self = shared_from_this()](const boost::system::error_code& ec) {
            if (!ec) {
                self->DoHeartbeat();
            }
        });
    }

    void DoHeartbeat() {
        std::cout << "Sending heartbeat..." << std::endl;
        Send(MSG_ID_HEARTBEAT, "");
        
        // 重新设置定时器
        _heartbeat_timer.expires_after(std::chrono::seconds(_heartbeat_interval));
        _heartbeat_timer.async_wait([self = shared_from_this()](const boost::system::error_code& ec) {
            if (!ec) {
                self->DoHeartbeat();
            }
        });
    }

    // --- 异步读取逻辑 ---
    void DoReadHeader() {
    async_read(_socket, buffer(&_recv_header, MSG_HEADER_TOTAL_LEN),
        [self = shared_from_this()](const boost::system::error_code& ec, size_t /*bytes*/) {
            if (!ec) {
                // --- 修改开始 ---
                // 将网络字节序转换为主机字节序
                self->_recv_header.msg_id = ntohs(self->_recv_header.msg_id);
                self->_recv_header.body_len = ntohs(self->_recv_header.body_len);
                // --- 修改结束 ---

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
            [self = shared_from_this()](const boost::system::error_code& ec, size_t /*bytes*/) {
                if (!ec) {
                    self->HandleMessage();
                    self->DoReadHeader();
                } else {
                    std::cerr << "Read body failed: " << ec.message() << std::endl;
                    self->Close();
                }
            });
    }

    // --- 异步写入逻辑 ---
    void DoWrite() {
        if (_send_queue.empty()) return;

        auto self = shared_from_this();
        auto& msg_to_send = _send_queue.front();

        // 为了确保消息头在异步写操作期间保持有效，我们将其分配在堆上，并用 shared_ptr 管理
        auto header_net = std::make_shared<MsgHeader>();
        header_net->msg_id = htons(msg_to_send->header.msg_id);
        header_net->body_len = htons(msg_to_send->header.body_len);

        std::vector<const_buffer> buffers;
        // 将指向堆上消息头的缓冲区和消息体的缓冲区加入发送序列
        buffers.push_back(buffer(header_net.get(), MSG_HEADER_TOTAL_LEN));
        if (msg_to_send->header.body_len > 0) {
            buffers.push_back(buffer(msg_to_send->body.data(), msg_to_send->header.body_len));
        }

        // 异步发送数据
        // lambda通过捕获header_net和msg_to_send的shared_ptr来保证数据在发送完成前都是有效的
        async_write(_socket, buffers,
            [self, header_net, msg_to_send](const boost::system::error_code& ec, size_t /*bytes*/) {
                if (!ec) {
                    std::lock_guard<std::mutex> lock(self->_send_mutex);
                    self->_send_queue.pop_front();
                    if (!self->_send_queue.empty()) {
                        self->DoWrite();
                    }
                }
                else {
                    std::cerr << "Write failed: " << ec.message() << std::endl;
                    self->Close();
                }
            });
    }

    // --- 消息处理 ---
    void HandleMessage() {
        switch (_recv_header.msg_id) {
            case MSG_ID_LOGIN_RSP: {
                LoginResponse rsp;
                if (_recv_header.body_len == sizeof(rsp)) {
                    std::memcpy(&rsp, _recv_body_buffer.data(), sizeof(rsp));
                    std::cout << "Received Login Response: result = " << rsp.result << std::endl;
                }
                break;
            }
            case MSG_ID_HEARTBEAT_RSP: {
                std::cout << "Received Heartbeat Response." << std::endl;
                break;
            }
            default:
                std::cout << "Received unknown message ID: " << _recv_header.msg_id << std::endl;
                break;
        }
    }

    io_context& _io_context;
    tcp::socket _socket;
    steady_timer _heartbeat_timer;
    int _heartbeat_interval;

    // 接收数据相关
    MsgHeader _recv_header;
    std::vector<char> _recv_body_buffer;

    // 发送数据相关
    std::deque<MessagePtr> _send_queue;
    std::mutex _send_mutex;
};

int main() {
    try {
        io_context ioc;
        auto client = std::make_shared<CClient>(ioc);

        client->Connect("127.0.0.1", SERVER_PORT);

        std::thread t([&ioc]() { ioc.run(); });

        std::cout << "Client started. Type 'login' to send a login request, or 'quit' to exit." << std::endl;

        std::string line;
        while (std::getline(std::cin, line)) {
            if (line == "quit") {
                client->Close();
                break;
            } else if (line == "login") {
                LoginRequest req;
                strcpy_s(req.username, "testuser");
                strcpy_s(req.password, "123456");
                client->Send(MSG_ID_LOGIN_REQ, std::string(reinterpret_cast<const char*>(&req), sizeof(req)));
                std::cout << "Sent login request." << std::endl;
            }
        }

        if (t.joinable()) {
            t.join();
        }

    } catch (std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
    }

    return 0;
}