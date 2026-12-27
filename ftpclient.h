#ifndef FTPCLIENT_H_INCLUDED
#define FTPCLIENT_H_INCLUDED

#include "tcpclient.h"
#include <string>
using namespace std;

// Kenh du lieu: ke thua TcpClient cua thu vien (khong sua thu vien),
// them ham gui co bao loi de put biet khi nao kenh bi ngat.
class FtpDataClient : public TcpClient
{
public:
    void setTimeout(int seconds);
    bool sendChecked(const char* buffer, unsigned int bufLen);
};

// FtpClient = kenh dieu khien (ke thua TcpClient) + mot kenh du lieu (dataClient).
// Lop CLI (FtpClientCLI) kiem tra da ket noi / da dang nhap truoc khi goi cac ham nay.
class FtpClient : public TcpClient
{
private:
    FtpDataClient dataClient;   // kenh du lieu, mo moi cho moi lan truyen tep (Passive Mode)
    string serverHost;          // dia chi Server da open, dung de mo kenh du lieu
    bool loggedIn;

public:
    FtpClient();
    bool isLoggedIn() { return loggedIn; }

    // C1 Dang nhap: open (nhan 220), roi USER (331) va PASS (230)
    bool open(const string& host, unsigned short port);
    int  sendUser(const string& user);          // tra ve ma phan hoi (230 hoac 331 la tot)
    bool sendPass(const string& pass);
    bool login(const string& user, const string& pass);

    bool pwd(string& path);                     // C2 PWD  -> 257
    bool cd(const string& dir);                 // C3 CWD  -> 250
    bool put(const string& localFile, const string& remoteDir);   // C4 PASV, TYPE I, STOR
    bool get(const string& remotePath, const string& localPath);  // C5 PASV, TYPE I, RETR
    bool rename(const string& oldName, const string& newName);    // C6 RNFR 350, RNTO 250
    bool list(const string& remoteDir);
    bool quit();                                // C7 QUIT -> 221, dong ket noi

private:
    int  readReply(string& text);                         // doc 1 phan hoi (co the nhieu dong), in ra man hinh
    int  sendCommand(const string& cmd, string& reply);   // gui lenh + doc phan hoi
    bool openDataChannel();                               // PASV, ket noi kenh du lieu, TYPE I
    void closeAll();                                      // dong ca 2 kenh, ve trang thai chua dang nhap
};

#endif
