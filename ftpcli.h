#ifndef FTPCLI_H_INCLUDED
#define FTPCLI_H_INCLUDED

#include "cli.h"
#include "ftpclient.h"

/*
    FtpClientCLI: giao dien dong lenh. Moi lenh CLI ung voi mot Use Case:
      login <host> [port] <user> <pass>    C1
      pwd                                  C2
      cd <thu muc>                         C3
      put <tep> <thu muc tren Server>      C4
      get <duong dan tren Server> [noi luu] C5
      rename <ten cu> <ten moi>            C6
      close                                C7 (gui QUIT, dong ket noi)
      quit                                 co san trong CmdLineInterface: thoat chuong trinh
*/
class FtpClientCLI : public CmdLineInterface
{
private:
    FtpClient client;

public:
    FtpClientCLI();
    virtual void initCmd();

private:
    void doLogin(char* cmd_argv[], int cmd_argc);
    void doPwd(char* cmd_argv[], int cmd_argc);
    void doCd(char* cmd_argv[], int cmd_argc);
    void doPut(char* cmd_argv[], int cmd_argc);
    void doGet(char* cmd_argv[], int cmd_argc);
    void doRename(char* cmd_argv[], int cmd_argc);
    void doClose(char* cmd_argv[], int cmd_argc);
    void doHelp(char* cmd_argv[], int cmd_argc);
    bool checkLoggedIn();
};

#endif // FTPCLI_H_INCLUDED
