#ifndef FTPCLIENT_H_INCLUDED
#define FTPCLIENT_H_INCLUDED

#include "tcpclient.h"
#include <string>
using namespace std;

class FtpDataClient : public TcpClient
{
public:
    void setTimeout(int seconds);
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
    bool isLoggedIn() { return loggedIn; }

    bool open(const string& host, unsigned short port);
    int  sendUser(const string& user);
    bool sendPass(const string& pass);
    bool login(const string& user, const string& pass);

    bool pwd(string& path);
    bool cd(const string& dir);
    bool put(const string& localFile, const string& remoteDir);
    bool get(const string& remotePath, const string& localPath);
    bool rename(const string& oldName, const string& newName);
    bool list(const string& remoteDir);
    bool quit();

private:
    int  readReply(string& text);
    int  sendCommand(const string& cmd, string& reply);
    bool openDataChannel();
    void closeAll();
};

#endif
