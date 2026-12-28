#ifndef FTPCLI_H_INCLUDED
#define FTPCLI_H_INCLUDED

#include "cli.h"
#include "ftpclient.h"

class FtpClientCLI : public CmdLineInterface
{
private:
    FtpClient client;

public:
    FtpClientCLI();
    ~FtpClientCLI();
    virtual void initCmd();

private:
    void doOpen(char* cmd_argv[], int cmd_argc);
    void doLogin(char* cmd_argv[], int cmd_argc);
    void doPwd(char* cmd_argv[], int cmd_argc);
    void doCd(char* cmd_argv[], int cmd_argc);
    void doPut(char* cmd_argv[], int cmd_argc);
    void doGet(char* cmd_argv[], int cmd_argc);
    void doRename(char* cmd_argv[], int cmd_argc);
    void doList(char* cmd_argv[], int cmd_argc);
    void doClose(char* cmd_argv[], int cmd_argc);
    void doHelp(char* cmd_argv[], int cmd_argc);
    bool checkLoggedIn();
};

#endif
