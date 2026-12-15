#ifndef FTPCLI_H_INCLUDED
#define FTPCLI_H_INCLUDED

#include "cli.h"
#include "ftpclient.h"

// Giao dien dong lenh cua FTP Client (ke thua CmdLineInterface cua thu vien).
// Moi lenh: kiem tra tham so va trang thai (da ket noi / da dang nhap), roi goi FtpClient.
class FtpClientCLI : public CmdLineInterface
{
private:
    FtpClient client;

public:
    FtpClientCLI();
    ~FtpClientCLI();                                      // C7: lenh quit -> gui QUIT truoc khi thoat
    virtual void initCmd();

private:
    void doOpen(char* cmd_argv[], int cmd_argc);          // C1 open <host> [port]
    void doLogin(char* cmd_argv[], int cmd_argc);         // C1 login (hoi User, Password)
    void doPwd(char* cmd_argv[], int cmd_argc);           // C2 pwd
    void doCd(char* cmd_argv[], int cmd_argc);            // C3 cd/cwd <thu muc>
    void doPut(char* cmd_argv[], int cmd_argc);           // C4 put <tep> <thu muc Server>
    void doGet(char* cmd_argv[], int cmd_argc);           // C5 get <duong dan Server> [noi luu]
    void doRename(char* cmd_argv[], int cmd_argc);        // C6 rename <ten cu> <ten moi>
    void doList(char* cmd_argv[], int cmd_argc);
    void doClose(char* cmd_argv[], int cmd_argc);         // C7 close
    void doHelp(char* cmd_argv[], int cmd_argc);
    bool checkLoggedIn();
};

#endif
