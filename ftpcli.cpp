#include "ftpcli.h"
#include <iostream>
#include <cstdlib>

FtpClientCLI::FtpClientCLI() : CmdLineInterface("ftp>")
{
    initCmd();
}

void FtpClientCLI::initCmd()
{
    addCmd("login",  CLI_CAST(&FtpClientCLI::doLogin));
    addCmd("pwd",    CLI_CAST(&FtpClientCLI::doPwd));
    addCmd("cd",     CLI_CAST(&FtpClientCLI::doCd));
    addCmd("put",    CLI_CAST(&FtpClientCLI::doPut));
    addCmd("get",    CLI_CAST(&FtpClientCLI::doGet));
    addCmd("rename", CLI_CAST(&FtpClientCLI::doRename));
    addCmd("close",  CLI_CAST(&FtpClientCLI::doClose));
    addCmd("help",   CLI_CAST(&FtpClientCLI::doHelp));
}

bool FtpClientCLI::checkLoggedIn()
{
    if (!client.isLoggedIn())
    {
        cout << "Chua dang nhap. Dung lenh login truoc." << endl;
        return false;
    }
    return true;
}

/*
    login <host> [port] <user> <pass>
    cmd_argv[0] la ten lenh, nen:  argc == 4 -> host user pass (cong 21)
                                   argc == 5 -> host port user pass
*/
void FtpClientCLI::doLogin(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 4 && cmd_argc != 5)
    {
        cout << "Cu phap: login <host> [port] <user> <pass>" << endl;
        return;
    }
    if (client.isConnected())
    {
        cout << "Da ket noi. Dung lenh close truoc khi login lai." << endl;
        return;
    }
    const char* host = cmd_argv[1];
    unsigned short port = 21;
    const char* user;
    const char* pass;
    if (cmd_argc == 5)
    {
        port = (unsigned short)atoi(cmd_argv[2]);
        user = cmd_argv[3];
        pass = cmd_argv[4];
    }
    else
    {
        user = cmd_argv[2];
        pass = cmd_argv[3];
    }

    if (!client.open(host, port))
    {
        cout << "Khong ket noi duoc toi Server." << endl;
        return;
    }
    if (client.login(user, pass))
        cout << "Dang nhap thanh cong." << endl;
    else
    {
        cout << "Dang nhap that bai." << endl;
        if (client.isConnected())
            client.quit();
    }
}

void FtpClientCLI::doPwd(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 1) { cout << "Cu phap: pwd" << endl; return; }
    if (!checkLoggedIn()) return;
    string path;
    if (client.pwd(path))
        cout << "Thu muc hien tai: " << path << endl;
    else
        cout << "Khong lay duoc duong dan." << endl;
}

void FtpClientCLI::doCd(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 2) { cout << "Cu phap: cd <thu muc>" << endl; return; }
    if (!checkLoggedIn()) return;
    if (client.cd(cmd_argv[1]))
        cout << "Da chuyen thu muc." << endl;
    else
        cout << "Khong chuyen duoc thu muc." << endl;
}

void FtpClientCLI::doPut(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 3) { cout << "Cu phap: put <tep> <thu muc tren Server>" << endl; return; }
    if (!checkLoggedIn()) return;
    if (client.put(cmd_argv[1], cmd_argv[2]))
        cout << "Upload xong." << endl;
    else
        cout << "Upload that bai." << endl;
}

void FtpClientCLI::doGet(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 2 && cmd_argc != 3)
    {
        cout << "Cu phap: get <duong dan tren Server> [noi luu]" << endl;
        return;
    }
    if (!checkLoggedIn()) return;

    string remotePath = cmd_argv[1];
    string localPath;
    if (cmd_argc == 3)
        localPath = cmd_argv[2];
    else                                   // mac dinh: cung ten, thu muc hien tai
    {
        size_t pos = remotePath.find_last_of('/');
        localPath = (pos == string::npos) ? remotePath : remotePath.substr(pos + 1);
    }
    if (client.get(remotePath, localPath))
        cout << "Tai xong." << endl;
    else
        cout << "Tai that bai." << endl;
}

void FtpClientCLI::doRename(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 3) { cout << "Cu phap: rename <ten cu> <ten moi>" << endl; return; }
    if (!checkLoggedIn()) return;
    if (client.rename(cmd_argv[1], cmd_argv[2]))
        cout << "Doi ten thanh cong." << endl;
    else
        cout << "Doi ten that bai." << endl;
}

void FtpClientCLI::doClose(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 1) { cout << "Cu phap: close" << endl; return; }
    if (!client.isConnected())
    {
        cout << "Chua ket noi." << endl;
        return;
    }
    client.quit();
    cout << "Da dong ket noi." << endl;
}

void FtpClientCLI::doHelp(char* cmd_argv[], int cmd_argc)
{
    cout << "login <host> [port] <user> <pass>   Dang nhap" << endl;
    cout << "pwd                                 Xem thu muc hien tai tren Server" << endl;
    cout << "cd <thu muc>                        Chuyen thu muc" << endl;
    cout << "put <tep> <thu muc tren Server>     Upload mot tep" << endl;
    cout << "get <duong dan Server> [noi luu]    Download mot tep" << endl;
    cout << "rename <ten cu> <ten moi>           Doi ten mot tep" << endl;
    cout << "close                               Dong ket noi (gui QUIT)" << endl;
    cout << "quit                                Thoat chuong trinh" << endl;
}
