#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <stdbool.h>
#include <time.h>
#include <sys/types.h>
#include <dirent.h>
#include <time.h>
#include <unistd.h>
#include <pwd.h>
#include <grp.h>
#include <sys/ioctl.h>
#include <limits.h>
#include <locale.h>

#define COLOR_RESET "\033[0m"//定义用于重置颜色的宏

char ca[256] = {0};//用ASCII码充当下标，标记字母是否出现过的数组

struct fileid //用于存放文件路径与inode
{
    char name[PATH_MAX];//使用linux系统单条路径最高上限保证安全
    long unsigned int inode;
};
struct wide//用于-l对齐的各列最大宽度
{
    int inode, block, nlink, size, user, group;
};

char filetype(char* s);//提前声明    
static const char *color(mode_t m);                         
void printfile(struct fileid flid, struct wide *w, char* s);
void indexprocess(char* s);
bool cmp_dictionary(char* a, char* b);
bool cmp_time(char* a, char* b);
void sort_dictionary(struct fileid arr[], int l, int r, char* s);
void sort_time(struct fileid arr[], int l, int r, char* s);

static const char *color(mode_t m)
{
    if(S_ISDIR(m) != 0)//若为目录则显示亮蓝
    {
        return "\033[01;34m";
    }
    if(S_ISLNK(m) != 0)//若为符号链接显示亮青
    {
        return "\033[01;36m";
    }
    if(S_ISREG(m) != 0 && (m & S_IXUSR) != 0)//可执行则显示亮绿
    {
        return "\033[01;32m";
    }
    if(S_ISCHR(m) != 0 || S_ISBLK(m) != 0)//设备显示亮黄
    {
        return "\033[01;33m";
    }
    if(S_ISFIFO(m) != 0)//管道显示黄
    {
        return "\033[33m";
    }
    if(S_ISSOCK(m) != 0)//套接字亮紫
    {
        return "\033[01;35m";
    }

    return NULL;//都不是则为普通文件，无色
}

void printfile(struct fileid flid, struct wide *w, char* s) //用于打印出所需内容（输入参数为包含文件名称与inode的结构体与地址）
{
    (void)s;//暂时未使用s，先转为void防止报警
    const char *base = strrchr(flid.name, '/');//找到最后一个‘/’
    base = (base != NULL) ? base + 1 : flid.name;//若有'/'则跳过，没有则使用整串

    struct stat st;
    int ok = (lstat(flid.name, &st) == 0);

    if(ca['i'] != 0)//检测命令i
    {
        printf("%*lu ",w->inode, flid.inode);//显示inode号
    }

    if(ca['l'] != 0 && ok != 0)//检测命令l
    {
        if(ca['s'] != 0)//检测命令s
        {
            printf("%*ld ",w->block, (long)(st.st_blocks / 2));//把512字节块数的st_blocks转换为kb为单位并输出磁盘块数大小
        }

        char perm[11];//建立权限字符缓冲区

        perm[0] = filetype(flid.name);//类型位
        perm[1] = (st.st_mode & S_IRUSR) ? 'r': '-';//判断有无所有者读权限，有则'r'，无则'-'
        perm[2] = (st.st_mode & S_IWUSR) ? 'w': '-';//判断有无所有者写权限
        perm[3] = (st.st_mode & S_IXUSR) ? ((st.st_mode & S_ISUID) ? 's': 'x') :((st.st_mode & S_ISUID) ? 'S' : '-');//先判断是否可所有者执行，再判断可否setuid
        perm[4] = (st.st_mode & S_IRGRP) ? 'r': '-';//判断有无组读权限
        perm[5] = (st.st_mode & S_IWGRP) ? 'w': '-';//判断有无组写权限
        perm[6] = (st.st_mode & S_IXGRP) ? ((st.st_mode & S_ISGID) ? 's': 'x') :((st.st_mode & S_ISGID) ? 'S' : '-');//先判断是否可组执行，再判断可否setgid
        perm[7] = (st.st_mode & S_IROTH) ? 'r': '-';//判断其他读
        perm[8] = (st.st_mode & S_IWOTH) ? 'w': '-';//判断其他写
        perm[9] = (st.st_mode & S_IXOTH) ? ((st.st_mode & S_ISVTX) ? 't': 'x') :((st.st_mode & S_ISVTX) ? 'T' : '-');//先判断其他执行，在判断sticky
        perm[10] = '\0';

        struct passwd *pw = getpwuid(st.st_uid);//根据uid查出用户名
        struct group *gr = getgrgid(st.st_gid);//根据gid查出组名
        char tbuf[64];
        time_t now = time(NULL);
        struct tm *tm = localtime(&st.st_mtime);//用localtime(&st.st_mtime)把time_t转成本地时间的struct tm*
        if(now - st.st_mtime > 15552000 || st.st_mtime > now)//六个月规则
        {
            strftime(tbuf, sizeof(tbuf), "%b %e  %Y", tm);//显示年份
        }
        else
        {
            strftime(tbuf, sizeof(tbuf), "%b %e %H:%M", tm);//显示时分
        }
        const char *clr = NULL;//用于存放文件名对应的颜色码
        if(isatty(STDOUT_FILENO) != 0)//读取成功且标准输出连接到终端上时
        {
            clr = color(st.st_mode);//将clr赋值为对应的颜色
        }
        printf("%s %*lu %-*s %-*s %*ld %s ", perm, w->nlink, (unsigned long)st.st_nlink, w->user, ((pw != NULL) ? pw->pw_name : "?"), w->group,  ((gr != NULL) ? gr->gr_name : "?"), w->size, (long)st.st_size, tbuf);//依序输出权限字符串，硬链接数，用户名，组名，文件大小，格式化后修改时间（文件名单独输出以便上色）
        if(clr != NULL)//当应该显示颜色时
        {
            printf("%s%s%s\n", clr, base, COLOR_RESET);//先显示带颜色的文件名后立刻重置颜色
        }
        else
        {
            printf("%s\n", base);//输出无色的文件名
        }
        return;
    }

    if(ca['l'] == 0 && ca['s'] != 0 && ok != 0)
    {
        printf("%*ld ", w->block, (long)(st.st_blocks / 2));//检测命令s,显示kb格式的磁盘块大小
    }

    if(ok != 0 && isatty(STDOUT_FILENO) != 0)//读取成功且标准输出连接到终端上时
    {
        const char *clr = color(st.st_mode);
        if(clr != NULL)//当应该显示颜色时
        {
            printf("%s%s%s\n", clr, base, COLOR_RESET);//先显示带颜色的内容后立刻重置颜色
            return;
        }
    }
    printf("%s\n", base);//保险
}

bool cmp_dictionary(char* a, char* b)//检查a与b的字典序大小
{
    return (strcoll(a, b) < 0);//返回true表示a在字典序上应排在b前面
}

bool cmp_time(char* a, char* b)//检查a与b的时间序大小
{
    struct stat sa, sb;
    if(lstat(a, &sa) < 0 || lstat(b, &sb) < 0)//防止获取文件状态信息失败
    {
        return (strcoll(a, b) < 0);//若失败则按字典序排
    }
    if(sa.st_mtime != sb.st_mtime)
    {
        return (sa.st_mtime > sb.st_mtime);//若成功则说明a最近更改，应放在b前
    }
    return (strcoll(a, b) < 0);//若失败则按字典序排兜底
}

void sort_dictionary(struct fileid arr[], int l, int r, char* s)//针对字典顺序的快速排序
{
    (void)s;//防警告占位符
    if(l >= r)
    {
        return;
    }
    int i = l , j = r;
    struct fileid pivot = arr[l + (r - l) / 2];//定义快速排序所需的基准点
    while(i <= j)//
    {
        while(i <= r &&cmp_dictionary(arr[i].name, pivot.name) == true)//从左找第一个>=pivot的
        {
            i++;
        }
        while (j >= l &&cmp_dictionary(pivot.name, arr[j].name) == true)//从右找第一个<=pivot的
        {
            j--;
        }
        if(i <= j)
        {
            struct fileid t = arr[i];
            arr[i] = arr[j];
            arr[j] = t;
            i++;
            j--;
        }
    }
    sort_dictionary(arr, l, j, s);//通过递归划分左右部分再次排序以实现快速排序
    sort_dictionary(arr, i, r, s);
}

void sort_time(struct fileid arr[], int l, int r, char* s)
{
    (void)s;//防警告占位
    if(l >= r)
    {
        return;
    }
    int i = l , j = r;
    struct fileid pivot = arr[l + (r - l) / 2];//定义快速排序所需的基准点
    while(i <= j)//
    {
        while(i <= r &&cmp_time(arr[i].name, pivot.name) == true)//从左找第一个>=pivot的
        {
            i++;
        }
        while (j >= l &&cmp_time(pivot.name, arr[j].name) == true)//从右找第一个<=pivot的
        {
            j--;
        }
        if(i <= j)
        {
            struct fileid t = arr[i];
            arr[i] = arr[j];
            arr[j] = t;
            i++;
            j--;
        }
    }
    sort_time(arr, l, j, s);//通过递归划分左右部分再次排序以实现快速排序
    sort_time(arr, i, r, s);
}

char filetype(char* s) //用于区分文件类型
{
    struct stat st;
    if(lstat(s, &st) < 0)//获取目录状态信息，失败则返回负值
    {
        return '?';//表示类型未知
    }
    if(S_ISDIR(st.st_mode) != 0)
    {
        return 'd';//检测类型是否为目录
    }
    if(S_ISLNK(st.st_mode) != 0)
    {
        return 'l';//检测类型是否为符号连接
    }
    if(S_ISREG(st.st_mode) != 0)
    {
        return '-';//检测是否为普通文件
    }
    if(S_ISCHR(st.st_mode) != 0)
    {
        return 'c';//检测是否为字符设备
    }
    if(S_ISBLK(st.st_mode) != 0)
    {
        return 'b';//检测是否为块设备
    }
    if(S_ISFIFO(st.st_mode) != 0)
    {
        return 'p';//检测是否为命名管道
    }
    if(S_ISSOCK(st.st_mode) != 0)
    {
        return 's';//检测是否为套接字
    }
    return '?';//保险，理论上不使用
}

void indexprocess(char* s) //用于处理目录下内容
{
    struct stat st;
    if(lstat(s, &st) < 0)//获取目录的状态信息，失败则返回-1
    {
        perror(s);//打印标准错误输出
        return;
    }

    if(S_ISDIR(st.st_mode) == 0)//使用宏S_ISDIR判断st中的st_mode是否表示一个目录,若不表示目录则为真
    {
        struct fileid f;
        snprintf(f.name, sizeof(f.name), "%s", s);//使用snprintf函数格式化输出到字符串
        f.inode = (long unsigned int)st.st_ino;//将st中的inode赋值给f

        struct wide w = {0};//填充结构体w中的各项内容用于对齐
        w.inode = snprintf(NULL, 0, "%lu", f.inode);//此类snprintf函数只返回对应格式化长度的大小
        w.block = snprintf(NULL, 0, "%ld", (long)(st.st_blocks / 2));
        w.nlink = snprintf(NULL, 0, "%lu", (unsigned long)(st.st_nlink));
        w.size = snprintf(NULL, 0, "%ld", (long)(st.st_size));
        struct passwd *pw = getpwuid(st.st_uid);
        struct group  *gr = getgrgid(st.st_gid);
        w.user = strlen((pw != NULL) ? pw->pw_name : "?");
        w.group = strlen((gr != NULL) ? gr->gr_name : "?");

        printfile(f, &w, s);//调用自定义的printfile函数打印出文件的名称
        return;
    }

    DIR *d = opendir(s);//使用opendir函数打开目录s，并返回指向目录流句柄类型DIR的指针到d
    if(d == NULL)//判断打开是否成功
    {
        if(errno != EACCES)//在权限不足时跳过，避免刷屏
        {
            fprintf(stderr,"myls: cannot open '%s': %s\n", s, strerror(errno));//分别格式化错误的路径与将错误原因转化为可读文本的strerror(errno)按格式输出到标准错误流
        }
        return;
    }

    int cap = 64, n = 0;//cap代表能存放的文件数，n代表实际已存放的文件
    struct fileid *arr = malloc(sizeof(struct fileid) * cap);
    if(arr == NULL)//防止arr内存分配失败
    {
        closedir(d);
        return;
    }

    struct dirent *de;//新建一个类型为表示目录项的结构体dirent的变量de
    while((de = readdir(d)) != NULL)//循环读取下一个目录项并判断其是否存在
    {
        if(ca['a'] == 0 && de->d_name[0] == '.')//在未输入a时过滤掉.开头的隐藏文件
        {
            continue;
        }

        if(n == cap)//在以存放的文件达到预设上限时对上限进行扩张(用realloc重新分配内存大小)
        {
            cap *= 2;
            struct fileid *temp = realloc(arr, sizeof(struct fileid) * cap);
            if(temp == NULL)//防止重分配失败
            {
                free(arr);
                closedir(d);
                return;
            }
            arr = temp;
        }

        size_t ls = strlen(s);
        int ret;
        if(ls > 0 && s[ls - 1] == '/')//判断目录路径s末尾是否已经带/，决定拼路径时是否再补分隔符
        {
            ret =  snprintf(arr[n].name, sizeof(arr[n].name), "%s%s",  s, de->d_name);
        }else
        {
            ret = snprintf(arr[n].name, sizeof(arr[n].name), "%s/%s",  s, de->d_name);
        }
        if(ret >= (int)sizeof(arr[n].name))//判断路径是否过长
        {
            fprintf(stderr, "myls: path too long, skip %s\n", de->d_name);//使用fprintf将针对路径过长的警告文本写入标准错误流stderr
            continue;
        }
        arr[n].inode = (long unsigned int)de->d_ino;//存入对应文件的inode
        n++;
    }
    closedir(d);

    if(ca['t'] != 0)
    {
        sort_time(arr, 0, n - 1, s);//若检测到命令t则按时间排
    }else
    {
        sort_dictionary(arr, 0, n - 1, s);//反之则默认按字典序
    }
    if(ca['r'] != 0)//检测到命令r则整个反转
    {
        for(int i = 0 , j = n - 1 ; i < j ; i++, j--)
        {
            struct fileid t = arr[i];
            arr[i] = arr[j];
            arr[j] = t;
        }
    }

    struct wide w = {0};//对w全部设为0
    if(ca['l'] != 0 || ca['i'] != 0 || ca['s'] != 0)//出现这三个命令时才需要设置输出的宽度
    {
        for(int i = 0 ; i < n ; i++)
        {
            struct stat stt;
            if(lstat(arr[i].name, &stt) < 0)//获取状态失败则跳过
            {
                continue;
            }
            int len;
            len = snprintf(NULL, 0, "%lu", arr[i].inode);//同样仅返回长度的值
            if(len > w.inode)//取较大的值
            {
                w.inode = len;
            }
            len = snprintf(NULL, 0, "%ld", (long)(stt.st_blocks / 2));
            if(len > w.block)
            {
                w.block = len;
            }
            len = snprintf(NULL, 0, "%lu", (unsigned long)(stt.st_nlink));
            if(len > w.nlink)
            {
                w.nlink = len;
            }
            len = snprintf(NULL, 0, "%ld", (long)stt.st_size);
            if(len > w.size)
            {
                w.size = len;
            }
            struct passwd *pw = getpwuid(stt.st_uid);
            struct group  *gr = getgrgid(stt.st_gid);
            len = strlen((pw != NULL) ? pw->pw_name : "?");
            if(len > w.user)
            {
                w.user = len;
            }
            len = strlen((gr != NULL) ? gr->gr_name : "?");
            if(len > w.group)
            { 
                w.group = len;
            } 
        }
    }

    if(ca['l'] != 0 || ca['s'] != 0)//计算并输出总kb格式的磁盘块大小
    {
        long total = 0;
        for(int i = 0 ; i < n ; i++)
        {
            struct stat ss;
            if(lstat(arr[i].name, &ss) == 0) 
            {
                total += ss.st_blocks / 2;
            }
        }
        printf("total %ld\n", total);
    }

    int duolie = (ca['l'] == 0 && ca['1'] == 0 && isatty(STDOUT_FILENO) != 0);//整句用于判断是否需要多列输出，'l'判断详细列表，'1'判断强制每行一个，isatty表示标准输出是终端
    if(duolie != 0 && n > 0)//若需要多列输出的话
    {
        int prefix_w = 0;//前缀宽度（-i 的 inode / -s 的块数）
        if(ca['i'] != 0)
        {
            prefix_w += w.inode + 1;//inode 宽度 + 1 个空格
        }
        if(ca['s'] != 0)
        {
            prefix_w += w.block + 1;//块数宽度 + 1 个空格
        }
        int maxlen = 0;
        for(int i = 0 ; i < n ; i++)
        {
            const char* b = strrchr(arr[i].name, '/');
            b = (b != NULL) ? (b + 1) : arr[i].name;
            int l = strlen(b);
            if(l > maxlen)//取最大的长度
            {
                maxlen = l;
            }
        }
        struct winsize ws;
        int width = ((ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) ? ws.ws_col : 80);//终端宽度，拿不到用 80
        int col_w = prefix_w + maxlen + 2;//每列总宽度= 前缀 + 名字 + 2 空格间隔
        int col = (width / col_w);//终端宽度除以每列宽度即为列数
        if(col < 1)//防止 col_w > width 时除出 0
        {
            col = 1;
        }
        for(int i = 0 ; i < n ; i++)
        {
            const char *b = strrchr(arr[i].name, '/');
            b = (b != NULL) ? (b + 1) : arr[i].name;
            int vis = strlen(b);//可见宽度，不算颜色码
            struct stat ss;
            int ss_ok = (lstat(arr[i].name, &ss) == 0);
            const char *clr = NULL;
            if(isatty(STDOUT_FILENO) != 0 && ss_ok != 0)//检测能否正常读取与是否终端输出
            {
                clr = color(ss.st_mode);//将clr赋值为对应的颜色
            }

            if(ca['i'] != 0)//-i
            {
                printf("%*lu ", w.inode, arr[i].inode);
            }
            if(ca['s'] != 0 && ss_ok != 0)//-s
            {
                printf("%*ld ", w.block, (long)(ss.st_blocks / 2));
            }

            if(clr != NULL)
            {
                printf("%s%s%s", clr, b, COLOR_RESET);
            }
            else
            {
                printf("%s", b);//输出无色文字
            }

            int is_last_in_row = (((i + 1) % col == 0) || (i == n - 1));//本行最后一个（换行点或全局最后一个）
            if(is_last_in_row == 0)//不是本行最后一个才补空格，末尾干净
            {
                for(int k = vis ; k < maxlen + 2 ; k++)
                {
                    putchar(' ');//手动补空格，颜色码不参与宽度计算
                }
            }
            if((i + 1) % col == 0)
            {
                printf("\n");
            }
        }
        if(n % col != 0)
        {
            printf("\n");
        }
    }
    else
    {
        for(int i = 0 ; i < n ; i++)//使用printfile逐个打印出文件名称
        {
            printfile(arr[i], &w, s);
        }
    }

    if(ca['R'] != 0)//检测子目录递归命令R
    {
        for(int i = 0 ; i < n ; i++)
        {
            struct stat sub;
            if(lstat(arr[i].name, &sub) < 0 || S_ISDIR(sub.st_mode) == 0)//若不是目录或检测文目录状态失败则跳过
            {
                continue;
            }
            const char *base = strrchr(arr[i].name, '/');//找出arr[i].name中'/'的位置
            base = ((base != NULL) ? base + 1 : arr[i].name);//若找到则跳过‘/’指向文件名，未找到则路径即为文件名
            if(strcmp(base, ".") == 0 || strcmp(base, "..") == 0)//标识当前目录与父目录，需跳过，不能递归进这两个特殊目录，否则-aR无限递归
            {
                continue;
            }
            DIR *test = opendir(arr[i].name);//先试打开，成功打目录头，打不开则跳过
            if(test == NULL)
            {
                continue;
            }
            closedir(test);
            printf("\n%s:\n", arr[i].name);//打印子目录头
            indexprocess(arr[i].name);//递归传递完整路径
        }
    }

    free(arr);//释放内存防止泄漏
}

int main(int argc, char* argv[]) //主函数，读取命令行参数并加以处理
{
    setlocale(LC_ALL, "");
    int pathnum = 0;//路径的数量
    char* paths[argc > 1 ? argc : 1];//用于存入非选项的参数

    for(int i = 0 ; i < argc ; i++)//先录入所有的参数
    {
        if(argv[i][0] == '-')
        {
            for(int j = 1 ; argv[i][j] != '\0' ; j++)
            {
                ca[(unsigned char)argv[i][j]]++;//直接使用ASCII码充当下标，记录命令中字母的出现次数
            }
        }else if(i > 0)
        {
            paths[pathnum++] = argv[i];//存入命令字符串本身
        }
    }

    if(pathnum == 0)//在没有给出路径的情况下则默认为当前目录
    {
        paths[pathnum++] = ".";//未给命令时使程序等价于ls .
    }
    int printed = 0;//是否已输出过内容
    for(int i = 0 ; i < pathnum ; i++)//导入函数中对目录逐个处理
    {
        struct stat st;
        if(lstat(paths[i], &st) == 0 && S_ISDIR(st.st_mode) != 0 && (pathnum > 1 || ca['R'] != 0))//判断是否需要在列出目录之前打印“路径：”作为标题
        {
            if(printed != 0)
            {
                printf("\n");
            }
            printf("%s:\n", paths[i]);
        }
        indexprocess(paths[i]);
        printed = 1;
    }

    return 0;
}