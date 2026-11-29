#ifndef FTPCLIENT_H_INCLUDED
#define FTPCLIENT_H_INCLUDED

#include "tcpclient.h"
#include <string>
using namespace std;

/*
    FtpClient: xu ly giao thuc FTP phia Client.
    - Ke thua TcpClient: kenh dieu khien la localsocket (thanh vien cua TcpClient)
    - dataClient: kenh du lieu (Passive Mode), mo moi lan upload/download
    Ten lop, ten ham khop voi class_client.mmd va cac seq_*.mmd
*/
class FtpClient : public TcpClient
{
private:
    TcpClient dataClient;   // kenh du lieu
    string serverHost;      // dia chi Server dang ket noi
    bool loggedIn;          // da dang nhap chua

public:
    FtpClient();

    // C1 login = open + login
    bool open(const string& serverHost, unsigned short port);
    bool login(const string& user, const string& pass);

    // C2 pwd, C3 cd
    bool pwd(string& path);
    bool cd(const string& dir);

    // C4 put, C5 get
    bool put(const string& localFile, const string& remoteDir);
    bool get(const string& remotePath, const string& localPath);

    // C6 rename
    bool rename(const string& oldName, const string& newName);

    // C7 close: gui QUIT roi dong ket noi
    bool quit();

    bool isLoggedIn() { return loggedIn; }

private:
    int  readReply(string& text);                         // doc phan hoi (ke ca nhieu dong), tra ma 3 chu so
    int  sendCommand(const string& cmd, string& reply);   // gui 1 lenh + doc phan hoi
    bool openPassiveChannel();                            // PASV, tinh cong, mo dataClient
};

#endif // FTPCLIENT_H_INCLUDED
