/* SPDX-License-Identifier: MIT
 * Small in-memory virtual filesystem. No physical disk persistence yet.
 */
#include "vfs.h"
#include <stddef.h>
static struct vfs_node nodes[VFS_NODES];
static void cp(char*d,const char*s,unsigned cap){unsigned i=0;while(s[i]&&i+1<cap){d[i]=s[i];i++;}d[i]=0;}
static int eq(const char*a,const char*b){while(*a&&*a==*b)a++,b++;return *a==*b;}
static int find(const char*p){for(int i=0;i<VFS_NODES;i++)if(nodes[i].used&&eq(nodes[i].path,p))return i;return -1;}
static int slot(void){for(int i=0;i<VFS_NODES;i++)if(!nodes[i].used)return i;return -1;}
static int parent_ok(const char*p){char b[VFS_PATH];cp(b,p,sizeof b);char*q=b;while(*q)q++;while(q>b&&q[-1]!='/')q--;if(q==b)return 1;if(q==b+1)return find("/")>=0; q[-1]=0;return find(b)>=0&&nodes[find(b)].directory;}
void vfs_init(void){for(int i=0;i<VFS_NODES;i++)nodes[i].used=0;int r=slot();nodes[r].used=1;nodes[r].directory=1;cp(nodes[r].path,"/",VFS_PATH);
 const char*dirs[]={"/system","/system/apps","/system/bin","/home","/home/guest","/documents","/downloads","/tmp","/etc"};for(unsigned i=0;i<sizeof dirs/sizeof dirs[0];i++)vfs_mkdir(dirs[i]);
 vfs_write("/etc/os-release","NAME=NextOS\nVERSION=95\nARCH=x86_64\n");vfs_write("/documents/Welcome.txt","Welcome to NextOS 95. This is the RAM virtual filesystem.\n");vfs_write("/system/apps/README.txt","Built-in apps: Calculator, Notes, Paint (text launch prototypes), File Manager, NAP Manager.\n");}
int vfs_exists(const char*p){return find(p)>=0;}int vfs_isdir(const char*p){int i=find(p);return i>=0&&nodes[i].directory;}
int vfs_mkdir(const char*p){if(find(p)>=0||!parent_ok(p))return 0;int i=slot();if(i<0)return 0;nodes[i].used=1;nodes[i].directory=1;cp(nodes[i].path,p,VFS_PATH);nodes[i].data[0]=0;return 1;}
int vfs_touch(const char*p){if(find(p)>=0)return 1;if(!parent_ok(p))return 0;int i=slot();if(i<0)return 0;nodes[i].used=1;nodes[i].directory=0;cp(nodes[i].path,p,VFS_PATH);nodes[i].data[0]=0;return 1;}
int vfs_write(const char*p,const char*d){if(!vfs_touch(p))return 0;int i=find(p);if(nodes[i].directory)return 0;cp(nodes[i].data,d,VFS_DATA);return 1;}
const char*vfs_read(const char*p){int i=find(p);return i>=0&&!nodes[i].directory?nodes[i].data:0;}
int vfs_remove(const char*p){int i=find(p);if(i<0||eq(p,"/"))return 0;for(int j=0;j<VFS_NODES;j++)if(nodes[j].used&&j!=i){const char*q=nodes[j].path;unsigned n=0;while(p[n]&&q[n]==p[n])n++;if(p[n]==0&&q[n]=='/')return 0;}nodes[i].used=0;return 1;}
unsigned vfs_list(const char*p,const char**names,unsigned max){unsigned c=0;for(int i=0;i<VFS_NODES&&c<max;i++)if(nodes[i].used&&i!=find(p)){const char*q=nodes[i].path;unsigned n=0;while(p[n]&&q[n]==p[n])n++;if(p[n]==0&&q[n]=='/'){q+=n+1;int nested=0;for(;*q;q++)if(*q=='/')nested=1;if(!nested)names[c++]=nodes[i].path;}}return c;}
