#include "ftpcli.h"
#include <iostream>
#include <cstdlib>
#include <cstdio>
#ifdef _WIN32
#include <conio.h>
#include <io.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

FtpClientCLI::FtpClientCLI() : CmdLineInterface("ftp>")
{
    initCmd();
}

// C7: khi thoat chuong trinh (lenh quit), neu con ket noi thi gui QUIT (cho 221)
FtpClientCLI::~FtpClientCLI()
{
    if (client.isConnected())
    {
        client.quit();
        cout << "Da dong ket noi." << endl;
    }
}

void FtpClientCLI::initCmd()
{
    addCmd("open",   CLI_CAST(&FtpClientCLI::doOpen));
    addCmd("login",  CLI_CAST(&FtpClientCLI::doLogin));
    addCmd("pwd",    CLI_CAST(&FtpClientCLI::doPwd));
    addCmd("cd",     CLI_CAST(&FtpClientCLI::doCd));
    addCmd("cwd",    CLI_CAST(&FtpClientCLI::doCd));   // C3: cwd la ten khac cua cd
    addCmd("put",    CLI_CAST(&FtpClientCLI::doPut));
    addCmd("get",    CLI_CAST(&FtpClientCLI::doGet));
    addCmd("rename", CLI_CAST(&FtpClientCLI::doRename));
    addCmd("list",   CLI_CAST(&FtpClientCLI::doList));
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

// Doc 1 dong tu ban phim (bo \r\n cuoi)
static bool readInput(const char* prompt, string& out)
{
    char buf[256];
    cout << prompt << flush;
    if (fgets(buf, sizeof(buf), stdin) == NULL)
        return false;
    size_t n = strlen(buf);
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r'))
        buf[--n] = '\0';
    out = buf;
    return true;
}

static bool isKeyboardInput()
{
#ifdef _WIN32
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(STDIN_FILENO) != 0;
#endif
}

static int readKeyWithoutEcho()
{
#ifdef _WIN32
    return _getch();
#else
    termios originalSettings, noEchoSettings;
    tcgetattr(STDIN_FILENO, &originalSettings);
    noEchoSettings = originalSettings;
    noEchoSettings.c_lflag &= ~(ECHO | ICANON);
    tcsetattr(STDIN_FILENO, TCSANOW, &noEchoSettings);
    int key = getchar();
    tcsetattr(STDIN_FILENO, TCSANOW, &originalSettings);
    return key;
#endif
}

static bool readPasswordMasked(const char* prompt, string& password)
{
    if (!isKeyboardInput())
        return readInput(prompt, password);

    const int KEY_ENTER = '\r';
    const int KEY_NEWLINE = '\n';
    const int KEY_BACKSPACE_WINDOWS = 8;
    const int KEY_BACKSPACE_LINUX = 127;
    const int KEY_EXTENDED_PREFIX_1 = 0;
    const int KEY_EXTENDED_PREFIX_2 = 224;

    password.clear();
    cout << prompt << flush;
    while (true)
    {
        int key = readKeyWithoutEcho();
        if (key == EOF)
            return false;
        if (key == KEY_ENTER || key == KEY_NEWLINE)
            break;
        if (key == KEY_EXTENDED_PREFIX_1 || key == KEY_EXTENDED_PREFIX_2)
        {
            readKeyWithoutEcho();
            continue;
        }
        if (key == KEY_BACKSPACE_WINDOWS || key == KEY_BACKSPACE_LINUX)
        {
            if (!password.empty())
            {
                password.erase(password.size() - 1);
                cout << "\b \b" << flush;
            }
            continue;
        }
        if (key >= 32)
        {
            password += (char)key;
            cout << '*' << flush;
        }
    }
    cout << endl;
    return true;
}

// Doi chuoi thanh so cong 1..65535
static bool parsePort(const char* s, unsigned short& port)
{
    char* end;
    long v = strtol(s, &end, 10);
    if (*s == '\0' || *end != '\0' || v < 1 || v > 65535)
        return false;
    port = (unsigned short)v;
    return true;
}

// C1: ket noi toi Server, cong mac dinh 21
void FtpClientCLI::doOpen(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 2 && cmd_argc != 3)
    {
        cout << "Cu phap: open <host> [port]" << endl;
        return;
    }
    if (client.isConnected())
    {
        cout << "Da ket noi. Dung lenh close truoc khi open lai." << endl;
        return;
    }
    unsigned short port = 21;
    if (cmd_argc == 3 && !parsePort(cmd_argv[2], port))
    {
        cout << "Cong khong hop le (1 den 65535)." << endl;
        return;
    }
    if (!client.open(cmd_argv[1], port))
        cout << "Khong ket noi duoc toi Server." << endl;
}

// C1: hoi User; neu Server tra 331 thi hoi Password
void FtpClientCLI::doLogin(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 1)
    {
        cout << "Cu phap: login" << endl;
        return;
    }
    if (!client.isConnected())
    {
        cout << "Chua ket noi. Dung lenh open truoc." << endl;
        return;
    }
    if (client.isLoggedIn())
    {
        cout << "Da dang nhap." << endl;
        return;
    }
    string user, pass;
    if (!readInput("User: ", user) || user.empty())
    {
        cout << "Huy dang nhap." << endl;
        return;
    }
    int code = client.sendUser(user);
    if (code == 230)
    {
        cout << "Dang nhap thanh cong." << endl;
        return;
    }
    if (code != 331)
    {
        cout << "Dang nhap that bai." << endl;
        return;
    }
    if (!readPasswordMasked("Password: ", pass))
    {
        cout << "Huy dang nhap." << endl;
        return;
    }
    if (client.sendPass(pass))
        cout << "Dang nhap thanh cong." << endl;
    else
        cout << "Dang nhap that bai. Co the dung lenh login de thu lai." << endl;
}

// C2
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

// C3 (cd va cwd cung goi ham nay)
void FtpClientCLI::doCd(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 2) { cout << "Cu phap: cd <thu muc> (hoac cwd <thu muc>)" << endl; return; }
    if (!checkLoggedIn()) return;
    if (client.cd(cmd_argv[1]))
        cout << "Da chuyen thu muc." << endl;
    else
        cout << "Khong chuyen duoc thu muc." << endl;
}

// C4
void FtpClientCLI::doPut(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 3) { cout << "Cu phap: put <tep> <thu muc tren Server>" << endl; return; }
    if (!checkLoggedIn()) return;
    if (client.put(cmd_argv[1], cmd_argv[2]))
        cout << "Upload xong." << endl;
    else
        cout << "Upload that bai." << endl;
}

// C5: neu khong ghi noi luu thi luu voi ten tep tren Server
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
    else                                   
    {
        size_t pos = remotePath.find_last_of('/');
        localPath = (pos == string::npos) ? remotePath : remotePath.substr(pos + 1);
    }
    if (client.get(remotePath, localPath))
        cout << "Tai xong." << endl;
    else
        cout << "Tai that bai." << endl;
}

// C6
void FtpClientCLI::doRename(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 3) { cout << "Cu phap: rename <ten cu> <ten moi>" << endl; return; }
    if (!checkLoggedIn()) return;
    if (client.rename(cmd_argv[1], cmd_argv[2]))
        cout << "Doi ten thanh cong." << endl;
    else
        cout << "Doi ten that bai." << endl;
}

void FtpClientCLI::doList(char* cmd_argv[], int cmd_argc)
{
    if (cmd_argc != 1 && cmd_argc != 2) { cout << "Cu phap: list [thu muc]" << endl; return; }
    if (!checkLoggedIn()) return;
    string remoteDir = (cmd_argc == 2) ? cmd_argv[1] : "";
    if (!client.list(remoteDir))
        cout << "Khong lay duoc danh sach." << endl;
}

// C7: gui QUIT, dong ket noi, chuong trinh van chay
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
    cout << "open <host> [port]" << endl;
    cout << "login" << endl;
    cout << "pwd" << endl;
    cout << "cd <thu muc>  (hoac cwd <thu muc>)" << endl;
    cout << "put <tep> <thu muc tren Server>" << endl;
    cout << "get <duong dan Server> [noi luu]" << endl;
    cout << "rename <ten cu> <ten moi>" << endl;
    cout << "list [thu muc]" << endl;
    cout << "close" << endl;
    cout << "help" << endl;
    cout << "quit  (gui QUIT neu dang ket noi, roi thoat)" << endl;
}

