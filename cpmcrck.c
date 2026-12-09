/* #includes */ /*{{{C}}}*//*{{{*/
#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "getopt_.h"
#include "cpmfs.h"
/*}}}*/

const char cmd[]="cpmcrck";

/* crc16 -- calculate the checksum used by CRCK 3.0 through 4.2 */ /*{{{*/
static unsigned int crc16(unsigned int crc, const unsigned char *buf, size_t count)
{
  size_t i;

  while (count--)
  {
    crc^=(unsigned int)*buf++<<8;
    for (i=0; i<8; ++i)
    {
      if (crc&0x8000) crc=(crc<<1)^0xa097;
      else crc<<=1;
      crc&=0xffff;
    }
  }
  return crc;
}
/*}}}*/

/* printName -- print a CP/M file name in 8.3 format */ /*{{{*/
static void printName(const char *name)
{
  const char *ext;
  size_t base;
  int i;

  ext=strrchr(name,'.');
  base=ext ? (size_t)(ext-name) : strlen(name);
  if (base>8) base=8;
  for (i=0; i<(int)base; ++i) putchar(toupper((unsigned char)name[i]));
  for (; i<8; ++i) putchar(' ');
  if (ext)
  {
    putchar('.');
    for (i=0; i<3; ++i)
    {
      if (ext[i+1]) putchar(toupper((unsigned char)ext[i+1]));
      else putchar(' ');
    }
  }
  else
  {
    for (i=0; i<4; ++i) putchar(' ');
  }
}
/*}}}*/

/* checksum -- calculate and print the checksum of one CP/M file */ /*{{{*/
static int checksum(const struct cpmInode *root, const char *name, int legacy)
{
  struct cpmInode ino;
  struct cpmFile file;
  unsigned int crc=0;
  ssize_t res;
  char buf[4096];

  if (cpmNamei(root,name,&ino)==-1)
  {
    fprintf(stderr,"%s: can not find %s: %s\n",cmd,name,boo);
    return 1;
  }
  if (cpmOpen(&ino,&file,O_RDONLY)==-1)
  {
    fprintf(stderr,"%s: can not open %s: %s\n",cmd,name,boo);
    return 1;
  }
  while ((res=cpmRead(&file,buf,sizeof(buf)))>0)
  {
    crc=crc16(crc,(unsigned char*)buf,(size_t)res);
  }
  if (res==-1)
  {
    fprintf(stderr,"%s: can not read %s: %s\n",cmd,name,boo);
    (void)cpmClose(&file);
    return 1;
  }
  if (cpmClose(&file)==EOF)
  {
    fprintf(stderr,"%s: can not close %s: %s\n",cmd,name,boo);
    return 1;
  }

  if (legacy) printf("-)FILE: %s CRC = %02X %02X\n",name+2,(crc>>8)&0xff,crc&0xff);
  else
  {
    printName(name+2);
    printf("   %04X\n",crc);
  }
  return 0;
}
/*}}}*/

int main(int argc, char *argv[]) /*{{{*/
{
  /* variables */ /*{{{*/
  const char *err;
  const char *image;
  const char *format;
  const char *devopts=NULL;
  int legacy=0;
  int c,i,usage=0,exitcode=0;
  struct cpmSuperBlock drive;
  struct cpmInode root;
  int gargc;
  char **gargv;
  /*}}}*/

  /* parse options */ /*{{{*/
  if (!(format=getenv("CPMTOOLSFMT"))) format=FORMAT;
  while ((c=getopt(argc,argv,"T:f:lh?"))!=EOF) switch(c)
  {
    case 'T': devopts=optarg; break;
    case 'f': format=optarg; break;
    case 'l': legacy=1; break;
    case 'h':
    case '?': usage=1; break;
  }

  if (optind>=(argc-1)) usage=1;
  else image=argv[optind++];

  if (usage)
  {
    fprintf(stderr,"Usage: %s [-f format] [-T dsktype] [-l] image user:file ...\n",cmd);
    exit(1);
  }
  /*}}}*/
  /* open image */ /*{{{*/
  if ((err=Device_open(&drive.dev,image,O_RDONLY,devopts)))
  {
    fprintf(stderr,"%s: cannot open %s (%s)\n",cmd,image,err);
    exit(1);
  }
  if (cpmReadSuper(&drive,&root,format,1)==-1)
  {
    fprintf(stderr,"%s: cannot read superblock (%s)\n",cmd,boo);
    exit(1);
  }
  /*}}}*/
  cpmglob(optind,argc,argv,&root,&gargc,&gargv);
  if (gargc==0)
  {
    fprintf(stderr,"%s: no matching files\n",cmd);
    exitcode=1;
  }
  if (!legacy && gargc>0)
  {
    printf("%-12s   CRCK\n","Name");
    printf("%-12s   ----\n","------------");
  }
  for (i=0; i<gargc; ++i)
  {
    if (checksum(&root,gargv[i],legacy)) exitcode=1;
  }
  cpmglobfree(gargv,gargc);
  cpmUmount(&drive);
  exit(exitcode);
}
/*}}}*/
