#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <map>
#include <any>
#include <stack>
#include <cassert>

#define ERROR throw std::runtime_error("ERROR")

enum class MethodID {
    CreateFile, // 返回文件指针
    CreateDirectory, // 返回目录指针
    FindFile, // 返回文件指针
    FindDirectory // 返回目录指针
};
auto rubbish_char = [](char ch)->bool {
    return (ch == '\n') || (ch == '\r') || (ch == '\f') || (ch == '\v') || (ch == '\t');
};
std::string cleanToken(std::string token) {
    while (token.size() && rubbish_char(token.back())) {
        token.pop_back();
    }
    return token;
}
std::vector<std::string> getTokenStream(std::string command) {
    std::istringstream istr(command);
    std::string tok;
    std::vector<std::string> tokstr{};
    while (istr >> tok) {
        tokstr.push_back(cleanToken(tok));
    }
    return tokstr;
}

class Item {
    friend class File;
    friend class Directory;
    friend class Shell;
    Item() = delete;
    Item(Item *parent, std::string name) : parent_(parent), name_(name) {};
    virtual ~Item() = default;
    Item *parent_;
    std::string name_;    
    // 统一约定address都包含当前的item，也就是说，top描述的是当前item
    virtual std::any operate(std::stack<std::string> address, MethodID method) = 0;
};
class File final : public Item {
    friend class Directory;
    friend class Shell;
    std::string context_;
    File() = delete;
    File(Item *parent, std::string name) : Item(parent, name), context_{} {};
    std::string &context() {
        return context_;
    }
    virtual std::any operate(std::stack<std::string> address, MethodID method) override {
        if (address.empty()) {
            ERROR;
        }
        if (name_ == address.top()) {
            address.pop();
        } else {
            ERROR;
        }
        // 文件必须是末端
        if (address.size()) {
            ERROR;
        }
        switch (method) {
            case MethodID::CreateFile:
                return this;
            case MethodID::CreateDirectory:
                ERROR;
            case MethodID::FindFile:
                return this;
            case MethodID::FindDirectory:
                ERROR;
            default:
                ERROR;
        }
    }
};
class Directory final : public Item  {
    friend class Shell;
    std::map<std::string, Item *> item_;
    Directory() = delete;
    Directory(Item *parent, std::string name) : Item(parent, name), item_{{".", this}, {"..", parent}} {}
    ~Directory() {
        for (auto &[na, it] : item_) {
            if (na != "." && na != "..") {
                delete it;
            }
        }
    }
    virtual std::any operate(std::stack<std::string> address, MethodID method) override {
        if (address.empty()) {
            ERROR;
        }
        if (name_ == address.top() || address.top() == "." || address.top() == "..") {
            address.pop();
        } else {
            ERROR;
        }
        std::string subitem{};
        switch (method) {
            case MethodID::CreateFile: // 注意，创建没有读写权限
                if (address.empty()) {
                    ERROR;
                } // 文件夹不能作为创建文件的末端
                subitem = address.top();

                if (address.size() == 1) { // 这就该是文件名    
                    if (item_.find(subitem) == item_.end()) { // 首次出现，创建文件
                        auto &file = (item_[subitem] = new File(this, subitem));
                        try {
                            return item_[subitem]->operate(address, method);
                        } catch (...) {
                            delete file;
                            item_.erase(subitem); // 创建失败
                            throw;
                        }
                    } else { // 已经出现过了，访问一下，防止它是目录
                        try {
                            return item_[subitem]->operate(address, method);
                        } catch (...) {
                            throw;
                        }
                    }
                } else { // 不是文件名
                    if (item_.find(subitem) == item_.end()) {
                        ERROR;
                    }
                    try {
                        return item_[subitem]->operate(address, method);
                    } catch (...) {
                        throw;
                    }
                }
            case MethodID::CreateDirectory:
                if (address.empty()) {
                    if (name_ == "/") {
                        ERROR;
                    }
                    return this;
                } // 当前就是最终文件夹
                subitem = address.top();
                
                if (address.size() == 1) {
                    if (item_.find(subitem) == item_.end()) { // 首次出现，创建目录
                        auto &directory = (item_[subitem] = new Directory(this, subitem));
                        try {
                            return item_[subitem]->operate(address, method);
                        } catch (...) {
                            delete directory;
                            item_.erase(subitem); // 创建失败
                            throw;
                        }
                    } else { // 已经出现过了，mkdir禁止重新创建
                        ERROR;
                    }
                } else {
                    if (item_.find(subitem) == item_.end()) {
                        ERROR;
                    }
                    try {
                        return item_[subitem]->operate(address, method);
                    } catch (...) {
                        throw;
                    }
                }
            case MethodID::FindFile:
                if (address.empty()) {
                    ERROR;
                } // 文件夹不能作查找文件的末端
                subitem = address.top();

                if (item_.find(subitem) == item_.end()) { // 找不到
                    ERROR;
                } else { // 找到了
                    try {
                        return item_[subitem]->operate(address, method);
                    } catch (...) {
                        throw;
                    }
                }
            case MethodID::FindDirectory:
                if (address.empty()) {
                    return this;
                } // 当前就是最终文件夹
                subitem = address.top();
                
                if (item_.find(subitem) == item_.end()) { // 找不到
                    ERROR;
                } else { // 找到了
                    try {
                        return item_[subitem]->operate(address, method);
                    } catch (...) {
                        throw;
                    }
                }
            default:
                ERROR;
        }
    }
};

/*
mkdir、cd、pwd、ls；
touch、cat、echo、tee；
*/
class Shell {
private:
    Directory root;
    Directory *working_directory;
    std::string absoluteAddressGetter(Item *item) noexcept {
        std::string address{};
        while (true) {
            if (item->name_ != "/") {
                if (address.empty()) {
                    address = item->name_;
                } else {
                    address = item->name_ + "/" + address;
                }
                item = item->parent_;
            } else {
                address = "/" + address;
                break;
            }
        }
        return address;
    }
    std::string convertToAbsoluteAddress(std::string address) noexcept {
        if (address.empty()) {
            return absoluteAddressGetter(working_directory);
        }
        if (address[0] == '/') {
            return address; // 已经是绝对路径
        }
        return absoluteAddressGetter(working_directory) + "/" + address;
    }
    std::stack<std::string> absoluteAddressLexer(std::string absolute_address) noexcept {
        std::vector<std::string> addr{};
        int pointer = 1;
        addr.push_back("/");
        absolute_address.push_back('/');
        std::string resstr{};
        while (static_cast<size_t>(pointer) < absolute_address.size()) {
            if (absolute_address[pointer] == '/') {
                if (resstr.size()) {
                    addr.push_back(resstr);
                    resstr.clear();
                }
            } else {
                resstr.push_back(absolute_address[pointer]);
            }
            ++pointer;
        }
        std::stack<std::string> stk{};
        while (addr.size()) {
            stk.push(addr.back());
            addr.pop_back();
        }
        return stk;
    }
    std::stack<std::string> addressLexer(std::string address) noexcept {
        return absoluteAddressLexer(convertToAbsoluteAddress(address));
    }
    void mkdir(std::istringstream& istr) {
        std::string address;
        istr >> address;
        std::stack<std::string> addr = addressLexer(address);
        root.operate(addr, MethodID::CreateDirectory);
    }
    void cd(std::istringstream& istr) {
        std::string address;
        istr >> address;
        std::stack<std::string> addr = addressLexer(address);
        working_directory = std::any_cast<Directory *>(root.operate(addr, MethodID::FindDirectory));
    }
    void pwd(std::ostringstream& ostr) {
        ostr << absoluteAddressGetter(working_directory) << "\n";
    }
    void ls(std::istringstream& istr, std::ostringstream& ostr) {
        std::string address;
        istr >> address;
        std::stack<std::string> addr = addressLexer(address);
        Directory *dir = std::any_cast<Directory *>(root.operate(addr, MethodID::FindDirectory));
        for (auto &[name, item] : dir->item_) {
            if (name == "." || name == "..") {
                continue;
            }
            ostr << name << "\n";
        }
    }
    void touch(std::istringstream& istr) {
        std::string address;
        istr >> address;
        std::stack<std::string> addr = addressLexer(address);
        root.operate(addr, MethodID::CreateFile);
    }
    void cat_file(std::istringstream& istr, std::ostringstream& ostr) {
        std::string address;
        std::string result{};
        while (istr >> address) {
            std::stack<std::string> addr = addressLexer(address);
            File *file = std::any_cast<File *>(root.operate(addr, MethodID::FindFile));
            result += file->context_;
        }
        ostr << result;
        return;
    }
    void cat_text(std::istringstream& istr, std::ostringstream& ostr) {
        ostr << istr.str();
    }
    void echo(std::istringstream& istr, std::ostringstream& ostr) {
        std::string context;
        std::string result;
        while (istr >> context) {
            result += context + " ";
        }
        if (result.size()) {
            result.pop_back(); // 删除尾随空格
        }
        result.push_back('\n');
        ostr << result;
    }
    // 先传入文件名，再传入文本
    void tee(std::istringstream& ifile, std::istringstream& istr, std::ostringstream& ostr) {
        std::string address;
        ifile >> address;
        std::stack<std::string> addr = addressLexer(address);
        File *file = std::any_cast<File *>(root.operate(addr, MethodID::CreateFile));
        file->context_ = istr.str();
        ostr << file->context_;
    }
    bool grammar_checker(std::vector<std::string> token_stream) {
        int tube_position = 0; // 处于0号位置
        token_stream.push_back("");
        int token_size = token_stream.size(), pointer = 0;
        std::string tube_command = "";
        bool redirect_in = false, redirect_out = false;
        bool is_cd = false;
        int wait_for_parameter = 0; // 当前命令还需要的参数
        int wait_for_parameter_redirect = 0;
        if (token_stream[0] == "exit") {
            if (token_size == 2) {
                return true;
            }
            return false;
        }
        while (pointer < token_size) {
            if (token_stream[pointer] == "|" || token_stream[pointer].empty()) { // 特殊token 管道段的分隔
                if (wait_for_parameter_redirect != 0) {
                    return false;
                }
                if (wait_for_parameter != -1 && wait_for_parameter != 0 && (!(tube_command == "ls" && wait_for_parameter == 1))) {
                    return false;
                } // 参数需求没有全部满足
                if (tube_command.empty()) {
                    return false;
                } // 空段
                if (token_stream[pointer].empty()) {
                    break;
                }
                if (is_cd) {
                    return false;
                }
                if (redirect_out) {
                    return false;
                } // 不是最后一段还出现了额外分段，意味着重定向输出不在最后
                tube_command = "";
                wait_for_parameter = 0;
                ++tube_position;
                ++pointer;
                continue;
            } // 先处理所有的管道分段情况
            if (tube_command.empty()) { // 管道段的首个token，这是命令
                tube_command = token_stream[pointer];
                if (tube_command == "mkdir" || tube_command == "ls" || tube_command == "touch" || tube_command == "tee") {
                    wait_for_parameter = 1;
                } else if (tube_command == "cd") {
                    is_cd = true;
                    wait_for_parameter = 1;
                    if (tube_position != 0) {
                        return false;
                    }
                } else if (tube_command == "pwd") {
                    wait_for_parameter = 0;
                } else if (tube_command == "cat" || tube_command == "echo") {
                    wait_for_parameter = -1; // 接受任意参数
                } else {
                    return false;
                }
                ++pointer;
                continue;
            } // 处理命令
            if (token_stream[pointer] == "<") { // 特殊token 重定向输入流
                if (wait_for_parameter_redirect) {
                    return false;
                }
                if (redirect_in || tube_position != 0) {
                    return false;
                } // 重定向过了，或者位置不对
                redirect_in = true;
                if (tube_command.empty()) {
                    return false;
                } // 没有前置命令接收重定向
                wait_for_parameter_redirect = 1; // 等待一个参数
                ++pointer;
                continue;
            }
            if (token_stream[pointer] == ">") { // 特殊token 重定向输出流
                if (wait_for_parameter_redirect) {
                    return false;
                }
                if (redirect_out) {
                    return false;
                }
                redirect_out = true;
                if (tube_command.empty()) {
                    return false;
                }
                wait_for_parameter_redirect = 1; // 等待一个参数
                ++pointer;
                continue;
            }
            // 普通参数
            if (wait_for_parameter_redirect) {
                --wait_for_parameter_redirect;
                ++pointer;
                continue;
            } // 重定向参数
            if (wait_for_parameter == 0) {
                return false;
            } // 多余参数
            if (wait_for_parameter == -1) {
                ++pointer;
                continue;
            } // 任意参数
            --wait_for_parameter;
            ++pointer;
        }
        return true;
    }
public:
    Shell() : root(&root, "/") {
        working_directory = &root;
    }
    void Execute(std::string command) {
        std::vector<std::string> token_stream = getTokenStream(command);
        if (token_stream.empty()) {
            return;
        }
        if (!grammar_checker(token_stream)) {
            ERROR;
        }
        if (token_stream[0] == "exit") {
            throw "EXIT";
        }
        int token_size = token_stream.size();
        std::stack<std::string> ifile_address{}, ofile_address{};
        std::vector<std::vector<std::string> > command_token_stream{std::vector<std::string>{}};
        for (int i = 0; i < token_size; ++i) {
            if (token_stream[i] == "<") {
                ifile_address = addressLexer(token_stream[++i]);
            } else if (token_stream[i] == ">") {
                ofile_address = addressLexer(token_stream[++i]);
            } else if (token_stream[i] == "|") {
                command_token_stream.push_back(std::vector<std::string>{});
            } else {
                command_token_stream.back().push_back(token_stream[i]);
            }
        }
        int command_size = command_token_stream.size();
        std::string parameter_string{};
        std::istringstream istr{};
        std::ostringstream ostr{};
        std::istringstream pstr{};
        File *ifile = nullptr; File *ofile = nullptr;
        bool is_redirect_out = false;
        istr.clear(); ostr.clear();
        for (int command = 0; command < command_size; ++command) {
            parameter_string.clear();
            for (int i = 1; i < static_cast<int>(command_token_stream[command].size()); ++i) {
                parameter_string += command_token_stream[command][i] + " ";
            } // 把参数列表还原下来
            pstr = std::istringstream(parameter_string);

            if (command == 0 && ifile_address.size()) { // 处理可能的输入重定向
                ifile = std::any_cast<File *>(root.operate(ifile_address, MethodID::FindFile));
                istr = std::istringstream(ifile->context_);
            } else {
                istr = std::istringstream(ostr.str()); // 获取上一次的输出作为输入
            }

            is_redirect_out = false;
            ostr = std::ostringstream{};
            if (command + 1 == command_size && ofile_address.size()) {
                ofile = std::any_cast<File *>(root.operate(ofile_address, MethodID::CreateFile));
                is_redirect_out = true;
            }

            // 以下是执行命令

            if (command_token_stream[command][0] == "mkdir") {
                mkdir(pstr);
            } else if (command_token_stream[command][0] == "cd") {
                cd(pstr);
            } else if (command_token_stream[command][0] == "pwd") {
                pwd(ostr);
            } else if (command_token_stream[command][0] == "ls") {
                ls(pstr, ostr);
            } else if (command_token_stream[command][0] == "touch") {
                touch(pstr);
            } else if (command_token_stream[command][0] == "cat") {
                if (parameter_string.empty()) {
                    cat_text(istr, ostr);
                } else {
                    cat_file(pstr, ostr);
                }
            } else if (command_token_stream[command][0] == "echo") {
                echo(pstr, ostr);
            } else if (command_token_stream[command][0] == "tee") {
                tee(pstr, istr, ostr);
            } else {
                ERROR;
            }

            // 以上是执行命令

            if (command + 1 == command_size) {
                if (is_redirect_out) {
                    ofile->context_ = ostr.str();
                } else {
                    std::cout << ostr.str();
                }
            }
        }
    }
}miniShell;
int main() {
    std::string command;
    while (std::getline(std::cin, command)) {
        try {
            miniShell.Execute(command);
        } catch (std::runtime_error err) {
            std::cout << err.what() << std::endl;
        } catch (...) {
            break;
        }
    }
    return 0;
}