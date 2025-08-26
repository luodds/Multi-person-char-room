#include "../../include/core/CSession.h"
#include "../../include/core/CServer.h"
#include "../../include/thread/ThreadPool.h"
#include "../../include/core/UserManager.h" // 引入UserManager
#include "../../include/utils/MessageDef.h" // 引入消息定义
#include <iostream>
#include <utility>

CSession::CSession(io_context& io_context, CServer* server)
    : _io_context(io_context), 
      _socket(io_context), 
      _server(server), 
      _is_closed(false),
      _is_logged_in(false) { // 初始化登录状态
    // 使用 UUID 生成一个唯一的会话 ID
    boost::uuids::uuid uuid = boost::uuids::random_generator()();
    _uuid = boost::uuids::to_string(uuid);
    // 初始化心跳时间
    HeartBeat();
}

CSession::~CSession() {
    // 析构时输出会话的 UUID
    std::cout << "Session destructed, uuid: " << _uuid << std::endl;
}

io_context& CSession::GetIoContext() {
    return _io_context; // 返回 io_context 供异步操作使用
}

tcp::socket& CSession::GetSocket() {
    return _socket; // 返回 socket 供读取和写入操作使用
}

std::string CSession::GetUuid() const {
    return _uuid; // 获取会话的 UUID
}

void CSession::Start() {
    // 启动会话时输出日志，并开始读取消息头
    std::cout << "New session started, uuid: " << _uuid << std::endl;
    HeartBeat(); // 初始化心跳时间
    DoReadHeader(); // 开始读取消息头
}

void CSession::Close() {
    if (_is_closed) return; // 如果已经关闭，则不再处理
    _is_closed = true;

    // 如果用户已经登录，则执行登出逻辑
    if (_is_logged_in) {
        // 1. 从UserManager中移除该用户
        UserManager::GetInstance().RemoveUser(_username);

        // 2. 广播用户下线通知
        UserLogoutNotify ntf;
        strncpy_s(ntf.username, sizeof(ntf.username), _username.c_str(), _TRUNCATE);
        UserManager::GetInstance().BroadcastMessage(MSG_ID_USER_LOGOUT_NTF, 
            std::string(reinterpret_cast<const char*>(&ntf), sizeof(ntf)),
            _username); // 广播给除自己外的所有人
        
        std::cout << "User logged out: " << _username << std::endl;
    }

    _socket.close(); // 关闭 socket 连接
    _server->ClearSession(_uuid); // 通知服务器清除该会話
}

void CSession::Send(uint16_t msg_id, const std::string& data) {
    auto msg = std::make_shared<Message>();
    msg->header.msg_id = msg_id;
    msg->header.body_len = static_cast<uint16_t>(data.length());
    msg->body.assign(data.begin(), data.end());

    // 使用 post 将后续的发送逻辑调度到 io_context 线程中执行
    // shared_from_this() 确保在 lambda 执行时 CSession 对象仍然存活
    auto self = shared_from_this();
    post(_io_context, [this, self, msg]() {
        std::lock_guard<std::mutex> lock(_send_mutex);
        bool write_in_progress = !_send_queue.empty();
        _send_queue.push_back(msg);

        if (!write_in_progress) {
            // 现在 DoWrite() 是在 io_context 线程中被安全调用的
            DoWrite();
        }
    });
}

void CSession::DoReadHeader() {
    // 异步读取消息头
    auto self = shared_from_this(); // 保持 shared_ptr，避免析构时对象被销毁
    async_read(_socket, buffer(&_recv_header, MSG_HEADER_TOTAL_LEN),
        [this, self](const boost::system::error_code& error, size_t bytes_transferred) {
            HandleReadHeader(error, bytes_transferred); // 读取完消息头后处理
        });
}

void CSession::HandleReadHeader(const boost::system::error_code& error, size_t bytes_transferred) {
    if (error || bytes_transferred != MSG_HEADER_TOTAL_LEN) {
        // 如果读取错误或读取的字节数不匹配，则关闭会话
        if (error != boost::asio::error::eof) {
            std::cerr << "HandleReadHeader error: " << error.message() << std::endl;
        }
        Close(); // 关闭会话
        return;
    }

    // 收到数据，更新心跳
    HeartBeat();

    // 将网络字节序（大端）转换为主机字节序（小端）
    _recv_header.msg_id = ntohs(_recv_header.msg_id);
    _recv_header.body_len = ntohs(_recv_header.body_len);

    if (_recv_header.body_len > 0) {
        // 如果消息体有内容，继续读取消息体
        DoReadBody();
    } else {
        // 如果没有消息体，则直接将任务投递给线程池
        auto task = Task{ shared_from_this(), std::make_shared<Message>(_recv_header.msg_id, 0, nullptr) };
        ThreadPool::getInstance().PostTask(std::move(task));
        // 继续读取下一个消息头
        DoReadHeader();
    }
}

void CSession::DoReadBody() {
    // 根据消息体长度，准备读取消息体数据
    _recv_body_buffer.resize(_recv_header.body_len);
    auto self = shared_from_this();
    async_read(_socket, buffer(_recv_body_buffer.data(), _recv_header.body_len),
        [this, self](const boost::system::error_code& error, size_t bytes_transferred) {
            HandleReadBody(error, bytes_transferred); // 读取完消息体后处理
        });
}

void CSession::HandleReadBody(const boost::system::error_code& error, size_t bytes_transferred) {
    if (error || bytes_transferred != _recv_header.body_len) {
        // 如果读取错误或读取的字节数不匹配，则关闭会话
        std::cerr << "HandleReadBody error: " << error.message() << std::endl;
        Close();
        return;
    }

    // 收到数据，更新心跳
    HeartBeat();

    // 将消息体的数据包裹成 MsgNode 任务，并投递到线程池
    auto task = Task{ shared_from_this(), std::make_shared<Message>(_recv_header.msg_id, _recv_header.body_len, _recv_body_buffer.data()) };
    ThreadPool::getInstance().PostTask(std::move(task));

    // 继续读取下一个消息头
    DoReadHeader();
}

void CSession::DoWrite() {
    // 异步写数据
    auto self = shared_from_this();
    auto& msg_to_send = _send_queue.front();

    // 创建一个在堆上分配的缓冲区，并使用 shared_ptr 管理其生命周期
    auto send_buffer = std::make_shared<std::vector<char>>(MSG_HEADER_TOTAL_LEN + msg_to_send->body.size());
    
    // 准备消息头（网络字节序）
    MsgHeader header_net = { htons(msg_to_send->header.msg_id), htons(msg_to_send->header.body_len) };
    
    // 拷贝消息头和消息体到缓冲区
    memcpy(send_buffer->data(), &header_net, MSG_HEADER_TOTAL_LEN);
    memcpy(send_buffer->data() + MSG_HEADER_TOTAL_LEN, msg_to_send->body.data(), msg_to_send->body.size());

    // 异步写入数据到 socket
    // lambda表达式会捕获 send_buffer (shared_ptr)，确保在异步写操作完成前，缓冲区内存保持有效
    async_write(_socket, buffer(*send_buffer),
        [this, self, send_buffer](const boost::system::error_code& error, size_t bytes_transferred) {
            HandleWrite(error, bytes_transferred); // 写完后处理
        });
}

void CSession::HandleWrite(const boost::system::error_code& error, size_t bytes_transferred) {
    if (error) {
        // 如果写入出错，则关闭会话
        std::cerr << "HandleWrite error: " << error.message() << std::endl;
        Close();
        return;
    }

    // 发送队列锁，确保线程安全
    std::lock_guard<std::mutex> lock(_send_mutex);
    _send_queue.pop_front(); // 发送完一条消息，从队列中移除
    if (!_send_queue.empty()) {
        // 如果队列中还有未发送的消息，继续发送
        DoWrite();
    }
}

// --- 用户信息相关方法 ---

void CSession::SetUsername(const std::string& username) {
    _username = username;
    _is_logged_in = true;
}

const std::string& CSession::GetUsername() const {
    return _username;
}

bool CSession::IsLoggedIn() const {
    return _is_logged_in;
}

// --- 心跳机制相关方法 ---

void CSession::HeartBeat() {
    _last_active_time = std::chrono::steady_clock::now();
}

bool CSession::IsAlive(int timeout_seconds) const {
    auto now = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::seconds>(now - _last_active_time);
    return duration.count() < timeout_seconds;
}
