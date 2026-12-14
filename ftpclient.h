#ifndef FTPCLIENT_H_INCLUDED
#define FTPCLIENT_H_INCLUDED

#include "tcpclient.h"
#include <string>
using namespace std;


// Kenh du lieu: them ham gui co bao loi, khong sua TcpClient cua thu vien
class FtpDataClient : public TcpClient
{
public:
    bool sendChecked(const char* buffer, unsigned int bufLen);
};

class FtpClient : public TcpClient
{
private:
    FtpDataClient dataClient; 
    string serverHost;      
    bool loggedIn;          

public:
    FtpClient();

    // C1 login = open + login
    bool open(const string& serverHost, unsigned short port);
    bool login(const string& user, const string& pass);
    int  sendUser(const string& user);
    bool sendPass(const string& pass);     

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
    int  readReply(string& text);
    void closeAll();                      
    bool requireLogin();                   
    bool prepareTransfer();                
    int  readReplyRaw(string& text);       
    void printReply(const string& text);   
    int  sendCommand(const string& cmd, string& reply);   
    bool openPassiveChannel();                            
};

#endif 
