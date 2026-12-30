#!/usr/bin/env python3
"""Compile the media store and upload receiver against simulated NOR flash."""
import pathlib, subprocess, tempfile
root = pathlib.Path(__file__).resolve().parents[1]
src = (root / 'firmware/bg02/tony_fitpro.h').read_text()
src = src[:src.index('/* --- Direct-to-LCD')].replace('#include "src/extra/libs/sjpg/tjpgd.h"', '') + '\n#endif\n'
main = r'''
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int8_t s8;
#define ATT_OP_NOTIFY 0
static u32 now; static u32 timer_get_ms(void){return now;}
static void ble_op_att_send_data(u16 h,u8*d,u16 n,int op){(void)h;(void)d;(void)n;(void)op;}
#include "media.h"
static u8 fl[0x200000], orig[0x200000]; static int erases, fail_at=-1;
#define CHECK(x) do{if(!(x)){printf("FAIL line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static int allowed(u32 a){return (a>=0x104000&&a<0x18D000)||(a>=0x1A4000&&a<0x1DA000);}
int tzflash_read(void*b,u32 n,u32 a){memcpy(b,fl+a,n);return n;}
int tzflash_write(const void*b,u32 n,u32 a){const u8*p=b;for(u32 i=0;i<n;i++){CHECK(allowed(a+i));CHECK((fl[a+i]&p[i])==p[i]);fl[a+i]&=p[i];}return n;}
int tzflash_ioctl(u32 c,u32 a){CHECK(c==200&&a%4096==0&&allowed(a));if(fail_at==erases++)return -1;memset(fl+a,255,4096);return 0;}
void wdt_clear(void){} u8 get_charge_online_flag(void){return 0;} u8 get_vbat_percent(void){return 90;}
u16 get_vbat_value(void){return 4000;} u8 bt_rcsp_ble_conn_num(void){return 1;}
void lcd_set_draw_area(u16 a,u16 b,u16 c,u16 d){} void lcd_draw_kistart(u8*x,u16 a,u16 b,u16 c,u16 d){} void lcd_wait_busy(void){}
u8 g_rcsp_own_ble_addr[6];
static void boot(void){memset(&g_tony_dir,0,sizeof g_tony_dir);media_ready=media_readonly=media_editing=0;media_slot=1;g_tony_rx_active=g_tony_media_dirty=0;tf_pending=tf_buffered=0;tony_media_init();}
static void w32(u8*p,u32 v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
static u32 cmd(u8 c,const u8*p,int n){static u8 f[700];f[0]=0xCD;f[1]=(n+5)>>8;f[2]=n+5;f[3]=0x1F;f[4]=1;f[5]=c;f[6]=n>>8;f[7]=n;memcpy(f+8,p,n);
 for(int i=0;i<n+8;i+=160)tony_fitpro_rx(f+i,n+8-i<160?n+8-i:160);return tf_status;}
static u8 buf[600*1024];
static int up(u32 len,int seed,int stop){
 u8 h[17]={0};w32(h,5538);h[4]=2;h[5]=8;w32(h+9,len+4);
 w32(buf,len);srand(seed);for(u32 i=0;i<len;i++)buf[4+i]=rand();
 buf[4]=0xFF;buf[5]=0xD8;buf[len+2]=0xFF;buf[len+3]=0xD9;
 int e0=erases;u32 r=cmd(2,h,17);if(r!=1000)return r;CHECK(erases==e0);
 u32 sum=0;for(u32 i=0;i<len+4;i++)sum+=buf[i];
 for(u32 i=0,s=1;i<len+4;i+=466,s++){u8 p[480];int n=len+4-i<466?len+4-i:466;p[0]=s>>8;p[1]=s;memcpy(p+2,buf+i,n);u32 c=0;for(int j=0;j<n+2;j++)c+=p[j];w32(p+2+n,c);
  if(s==3){p[5]^=1;CHECK(cmd(1,p,n+6)==1002);p[5]^=1;}  /* corrupted chunk is refused, then resent */
  int e=erases;r=cmd(1,p,n+6);if(r!=1000+s)return r;CHECK(erases-e<=1);
  if(s==4)CHECK(cmd(1,p,n+6)==1004);                   /* duplicate chunk */
  if(stop&&(int)s==stop)return -1;}
 u8 t[4];w32(t,sum);r=cmd(3,t,4);
 if(r==2){tony_media_item_t*it=&g_tony_dir.items[g_tony_dir.count-1];CHECK(it->len==len&&!memcmp(fl+it->off,buf+4,len));g_tony_media_dirty=0;g_tony_rx_active=0;}
 return r;}
int main(void){
 for(u32 i=0;i<sizeof fl;i++)fl[i]=i*7+(i>>9);
 memset(fl+0x1A4000,255,0x36000);memcpy(orig,fl,sizeof fl);
 /* Tony's 6-slot index is picked up and survives until the first commit. */
 u32 old[28]={0x544F4E5A,9,2,0x1A6000,5000,2,8192,0x1B0000,9000,1,12288};old[27]=tony_crc32((u8*)old,108);
 memcpy(fl+0x1A4000,old,112);boot();CHECK(media_ready&&g_tony_dir.count==2&&g_tony_dir.items[1].off==0x1B0000);
 CHECK(tony_media_free_bytes()==(756-20)*1024&&tony_media_max_file()==548*1024);
 CHECK(up(9000,1,0)==2);CHECK(!memcmp(fl+0x1A4000,old,112));
 boot();CHECK(g_tony_dir.count==3&&g_tony_dir.seq==10);
 CHECK(tony_media_delete(0,0)==0);boot();CHECK(g_tony_dir.count==2);
 /* Damaged old index is not trusted. */
 memset(fl+0x1A4000,255,8192);old[3]^=4096;memcpy(fl+0x1A4000,old,112);boot();CHECK(!media_ready);
 CHECK(tony_media_reset()==0);boot();CHECK(media_ready&&!g_tony_dir.count);
 /* Biggest file fills MODE exactly; one byte more is refused. */
 CHECK(up(548*1024+1,2,0)==5);CHECK(up(548*1024,2,0)==2);CHECK(g_tony_dir.items[0].off==0x104000);
 CHECK(tony_media_max_file()==208*1024);CHECK(up(208*1024,3,0)==2);CHECK(tony_media_free_bytes()==0&&up(100,4,0)==5);
 boot();CHECK(g_tony_dir.count==2&&tony_media_delete(0,1)==0&&!g_tony_dir.count);
 /* Interrupted upload and failed erase leave the gallery alone; retry works. */
 CHECK(up(20000,5,0)==2);CHECK(up(300000,6,40)==-1);boot();CHECK(g_tony_dir.count==1);
 fail_at=erases+2;CHECK(up(30000,7,0)==1);fail_at=-1;boot();CHECK(g_tony_dir.count==1&&up(30000,7,0)==2);
 /* All 24 slots, reboots between. */
 for(int i=2;i<24;i++){CHECK(up(20000+i,10+i,0)==2);boot();CHECK((int)g_tony_dir.count==i+1);}
 CHECK(up(100,40,0)==5);
 for(int i=0;i<24;i++)for(int j=0;j<i;j++){tony_media_item_t*a=&g_tony_dir.items[i],*b=&g_tony_dir.items[j];CHECK(a->off+a->alloc<=b->off||b->off+b->alloc<=a->off);}
 /* Torn newest index rolls back one step. */
 u32 at=media_slot?0x1A5000:0x1A4000;fl[at+20]=0;fl[at+40]=0;boot();CHECK(media_ready&&g_tony_dir.count==23);
 for(u32 i=0;i<sizeof fl;i++)if(!allowed(i))CHECK(fl[i]==orig[i]);
 puts("media store: all checks passed");}
'''
with tempfile.TemporaryDirectory() as d:
    d = pathlib.Path(d)
    (d / 'media.h').write_text(src); (d / 't.c').write_text(main)
    build = ['cc', '-g', '-w', '-I', d, d / 't.c', '-o', d / 't']
    # Sanitizer runtimes are optional on some distros.
    if subprocess.run(build + ['-fsanitize=address,undefined'], capture_output=True).returncode:
        print('note: sanitizers unavailable')
        subprocess.run(build, check=True)
    subprocess.run([d / 't'], check=True)
