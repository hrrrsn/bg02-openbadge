#!/usr/bin/env python3
"""Compile the media store and upload receiver against simulated NOR flash."""
import pathlib, subprocess, tempfile
root = pathlib.Path(__file__).resolve().parents[1]
main = r'''
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int8_t s8;
#define ATT_OP_NOTIFY 0
static u32 now; static u32 timer_get_ms(void){return now;}
static u8 sent[2048]; static int nsent,maxpkt;
static void ble_op_att_send_data(u16 h,u8*d,u16 n,int op){(void)h;(void)op;if(nsent+n<=(int)sizeof sent)memcpy(sent+nsent,d,n);nsent+=n;if(n>maxpkt)maxpkt=n;}
#include "common.h"
#include "settings.h"
#include "media.h"
#include "protocol.h"
static u8 fl[0x200000], orig[0x200000]; static int erases, fail_at=-1;
#define CHECK(x) do{if(!(x)){printf("FAIL line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static int allowed(u32 a){return (a>=0x104000&&a<0x18D000)||(a>=0x1A4000&&a<0x1DA000);}
int tzflash_read(void*b,u32 n,u32 a){memcpy(b,fl+a,n);return n;}
int tzflash_write(const void*b,u32 n,u32 a){const u8*p=b;for(u32 i=0;i<n;i++){CHECK(allowed(a+i));CHECK((fl[a+i]&p[i])==p[i]);fl[a+i]&=p[i];}return n;}
int tzflash_ioctl(u32 c,u32 a){CHECK(c==200&&a%4096==0&&allowed(a));if(fail_at==erases++)return -1;memset(fl+a,255,4096);return 0;}
void wdt_clear(void){} u8 get_charge_online_flag(void){return 0;} u8 get_vbat_percent(void){return 90;}
u16 get_vbat_value(void){return 4000;} u8 bt_rcsp_ble_conn_num(void){return 1;}
void lcd_set_draw_area(u16 a,u16 b,u16 c,u16 d){} void lcd_draw_kistart(u8*x,u16 a,u16 b,u16 c,u16 d){} void lcd_wait_busy(void){}
volatile u16 g_bg02_ad_raw,g_bg02_ad_scans; u8 bg02_key_line_low(void){return 0;}
u8 g_rcsp_own_ble_addr[6]={1,2,3,4,5,6};
static u8 cfg[8];static int ncfg;
int syscfg_read(u16 i,void*b,u16 n){CHECK(i==48);if(n>ncfg)return 0;memcpy(b,cfg,n);return n;}
int syscfg_write(u16 i,const void*b,u16 n){CHECK(i==48&&n<=8);memcpy(cfg,b,n);ncfg=n;return n;}
static void boot(void){memset(&g_ob_dir,0,sizeof g_ob_dir);media_ready=media_readonly=media_editing=0;media_slot=1;g_ob_rx_active=g_ob_media_dirty=0;tf_pending=tf_buffered=0;ob_media_init();}
static void w32(u8*p,u32 v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
static u32 cmd(u8 c,const u8*p,int n){static u8 f[700];f[0]=0xCD;f[1]=(n+5)>>8;f[2]=n+5;f[3]=0x1F;f[4]=1;f[5]=c;f[6]=n>>8;f[7]=n;memcpy(f+8,p,n);
 for(int i=0;i<n+8;i+=160)ob_fitpro_rx(f+i,n+8-i<160?n+8-i:160);return tf_status;}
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
 if(r==2){ob_media_item_t*it=&g_ob_dir.items[g_ob_dir.count-1];CHECK(it->len==len&&!memcmp(fl+it->off,buf+4,len));g_ob_media_dirty=0;g_ob_rx_active=0;}
 return r;}
/* Send one OpenBadge command; returns the status byte, payload in sent+8. */
static int ob(u8 c,const void*p,int n){u8 f[80]={0xCD,0,(u8)(n+5),0x4F,1,c,0,(u8)n};memcpy(f+8,p,n);nsent=maxpkt=0;tf_ccc=1;ob_fitpro_rx(f,n+8);
 CHECK(nsent>=9&&sent[0]==0xCD&&tf_be(sent+1,2)==nsent-3&&sent[3]==0x4F&&sent[5]==c&&tf_be(sent+6,2)==nsent-8);return sent[8];}
static void openbadge(void){
 u8 p[40];ob_media_reset();for(int i=0;i<5;i++)CHECK(up(5000+i*4096,50+i,0)==2);
 CHECK(ob(1,p,0)==0&&sent[11]==get_vbat_percent()&&sent[13]==5&&sent[14]==32&&tf_be(sent+21,4)==756*1024);
 CHECK(tf_be(sent+25,4)==ob_media_free_bytes()&&!memcmp(sent+43,"v",1)&&maxpkt==20);
 CHECK(ob(2,p,0)==0&&sent[9]==5);u32 seq=tf_be(sent+10,4);CHECK(seq==g_ob_dir.seq);
 u32 id[5];for(int i=0;i<5;i++){u8*e=sent+14+i*11;ob_media_item_t*it=&g_ob_dir.items[i];CHECK(tf_be(e,4)==it->len&&tf_be(e+4,2)*4096==it->alloc&&e[6]==2);id[i]=tf_be(e+7,4);for(int j=0;j<i;j++)CHECK(id[i]!=id[j]);}
 /* Whole file comes back unchanged, in the packet size asked for. */
 ob_media_item_t it=g_ob_dir.items[3];u32 got=0;
 while(got<it.len){w32(p,seq);p[4]=3;w32(p+5,got);p[9]=480>>8;p[10]=480&255;p[11]=160;CHECK(ob(5,p,12)==0&&sent[9]==3&&tf_be(sent+10,4)==got&&maxpkt<=160);
  int k=nsent-14;CHECK(k>0&&k<=480&&!memcmp(sent+14,fl+it.off+got,k));got+=k;}
 CHECK(got==it.len);w32(p+5,it.len);CHECK(ob(5,p,12)==1&&maxpkt<=20);p[4]=5;w32(p+5,0);CHECK(ob(5,p,12)==1);
 p[4]=0;p[9]=2;p[10]=0;CHECK(ob(5,p,12)==1);
 /* Reorder, then the old sequence number is refused. */
 ob_media_dir_t before=g_ob_dir;w32(p,seq);u8 o[5]={4,0,1,3,2};memcpy(p+4,o,5);CHECK(ob(4,p,9)==0&&g_ob_dir_changed);
 for(int i=0;i<5;i++)CHECK(g_ob_dir.items[i].off==before.items[o[i]].off);
 CHECK(tf_be(sent+9,4)==seq+1);p[4]=0;CHECK(ob(3,p,5)==3&&g_ob_dir.count==5);CHECK(ob(4,p,9)==3);
 w32(p,seq+1);p[4]=p[5]=0;CHECK(ob(4,p,9)==4);p[4]=9;CHECK(ob(4,p,9)==4);CHECK(ob(4,p,8)==1);
 /* Busy while an upload runs; delete removes exactly the named item. */
 g_ob_rx_active=1;p[4]=1;CHECK(ob(3,p,5)==2);g_ob_rx_active=0;
 CHECK(ob(3,p,5)==0&&g_ob_dir.count==4);boot();CHECK(g_ob_dir.count==4&&g_ob_dir.items[0].off==before.items[4].off&&g_ob_dir.items[1].off==before.items[1].off);
 w32(p,g_ob_dir.seq);p[4]=4;CHECK(ob(3,p,5)==1);CHECK(ob(3,p,3)==1);
 /* Settings: checked, saved, survive a reload; damaged values are ignored. */
 CHECK(!ob_settings_load());CHECK(ob(6,p,0)==0&&sent[9]==OB_SET_N);
 p[0]=OB_SLIDE;p[1]=4;CHECK(ob(7,p,2)==0&&sent[10+OB_SLIDE]==4&&ob_set_apply);p[1]=7;CHECK(ob(7,p,2)==1&&ob_set[OB_SLIDE]==4);p[0]=OB_SET_N;p[1]=0;CHECK(ob(7,p,2)==1);
 ob_set_dirty=1;ob_settings_save();ob_set[OB_SLIDE]=0;CHECK(ob_settings_load()&&ob_set[OB_SLIDE]==4);
 cfg[1+OB_SLIDE]=99;ob_set[OB_SLIDE]=1;CHECK(ob_settings_load()&&ob_set[OB_SLIDE]==1);
 {u8 v4[7]={4,3,2,1,5,1,1};memcpy(cfg,v4,7);ncfg=7;ob_ble_off=0;ob_set[OB_SHUFFLE]=0;CHECK(ob_settings_load()&&ob_ble_off&&!ob_set[OB_SHUFFLE]);for(int i=0;i<5;i++)CHECK(ob_set[i]==v4[i+1]);}  /* saved by v1.0.21 */
 memset(cfg,0,8);cfg[1+OB_SLIDE]=99;cfg[0]=1;ncfg=6;ob_ble_off=1;cfg[1+OB_SLIDE]=4;CHECK(!ob_ble_off==0&&ob_settings_load()&&ob_set[OB_SLIDE]==0);cfg[0]=9;CHECK(!ob_settings_load());
 p[0]=0;CHECK(ob(8,p,1)==1&&!g_ob_dbg_cmd);p[0]=0x55;CHECK(ob(8,p,1)==0&&g_ob_dbg_cmd==1);CHECK(ob(99,p,0)==1);
 for(int i=4;i<32;i++)CHECK(up(5000,90+i,0)==2);CHECK(up(5000,1,0)==5);CHECK(ob(2,p,0)==0&&sent[9]==32&&nsent==14+32*11&&maxpkt==20);
 /* Reorder a full gallery: backwards, then a repeated item near the end is refused. */
 before=g_ob_dir;u8 r[36];w32(r,g_ob_dir.seq);for(int i=0;i<32;i++)r[4+i]=31-i;CHECK(ob(4,r,36)==0);
 for(int i=0;i<32;i++)CHECK(g_ob_dir.items[i].off==before.items[31-i].off);
 w32(r,g_ob_dir.seq);r[4]=r[5]=30;CHECK(ob(4,r,36)==4);boot();CHECK(g_ob_dir.count==32);
}
int main(void){
 for(u32 i=0;i<sizeof fl;i++)fl[i]=i*7+(i>>9);
 memset(fl+0x1A4000,255,0x36000);memcpy(orig,fl,sizeof fl);
 /* The old 6-slot index is picked up and survives until the first commit. */
 u32 old[28]={0x544F4E5A,9,2,0x1A6000,5000,2,8192,0x1B0000,9000,1,12288};old[27]=ob_crc32((u8*)old,108);
 memcpy(fl+0x1A4000,old,112);boot();CHECK(media_ready&&g_ob_dir.count==2&&g_ob_dir.items[1].off==0x1B0000);
 CHECK(ob_media_free_bytes()==(756-20)*1024&&ob_media_max_file()==548*1024);
 CHECK(up(9000,1,0)==2);CHECK(!memcmp(fl+0x1A4000,old,112));
 boot();CHECK(g_ob_dir.count==3&&g_ob_dir.seq==10);
 CHECK(ob_media_delete(0,0)==0);boot();CHECK(g_ob_dir.count==2);
 /* So is the 24-slot index of v1.0.21, full, newest slot first. */
 {static u32 v[101];memset(v,0,sizeof v);v[0]=0x4F424431;v[1]=77;v[2]=24;for(int i=0;i<24;i++){v[3+i*4]=0x1A6000+i*8192;v[4+i*4]=5000+i;v[5+i*4]=2;v[6+i*4]=8192;}
  v[99]=ob_crc32((u8*)v,396);memset(fl+0x1A4000,255,8192);memcpy(fl+0x1A5000,v,400);boot();
  CHECK(media_ready&&media_slot==1&&g_ob_dir.count==24&&g_ob_dir.seq==77&&g_ob_dir.items[23].len==5023);
  CHECK(up(9000,1,0)==2&&!memcmp(fl+0x1A5000,v,400));boot();CHECK(g_ob_dir.count==25&&g_ob_dir.seq==78&&g_ob_dir.items[23].off==0x1A6000+23*8192);
  memset(fl+0x1A4000,255,8192);v[50]^=1;memcpy(fl+0x1A5000,v,400);boot();CHECK(!media_ready);}
 /* Damaged old index is not trusted. */
 memset(fl+0x1A4000,255,8192);old[3]^=4096;memcpy(fl+0x1A4000,old,112);boot();CHECK(!media_ready);
 CHECK(ob_media_reset()==0);boot();CHECK(media_ready&&!g_ob_dir.count);
 /* Biggest file fills MODE exactly; one byte more is refused. */
 CHECK(up(548*1024+1,2,0)==5);CHECK(up(548*1024,2,0)==2);CHECK(g_ob_dir.items[0].off==0x104000);
 CHECK(ob_media_max_file()==208*1024);CHECK(up(208*1024,3,0)==2);CHECK(ob_media_free_bytes()==0&&up(100,4,0)==5);
 boot();CHECK(g_ob_dir.count==2&&ob_media_delete(0,1)==0&&!g_ob_dir.count);
 /* Interrupted upload and failed erase leave the gallery alone; retry works. */
 CHECK(up(20000,5,0)==2);CHECK(up(300000,6,40)==-1);boot();CHECK(g_ob_dir.count==1);
 fail_at=erases+2;CHECK(up(30000,7,0)==1);fail_at=-1;boot();CHECK(g_ob_dir.count==1&&up(30000,7,0)==2);
 /* All 32 slots, reboots between. */
 for(int i=2;i<32;i++){CHECK(up(20000+i,10+i,0)==2);boot();CHECK((int)g_ob_dir.count==i+1);}
 CHECK(up(100,40,0)==5);
 for(int i=0;i<32;i++)for(int j=0;j<i;j++){ob_media_item_t*a=&g_ob_dir.items[i],*b=&g_ob_dir.items[j];CHECK(a->off+a->alloc<=b->off||b->off+b->alloc<=a->off);}
 /* Torn newest index rolls back one step. */
 u32 at=media_slot?0x1A5000:0x1A4000;fl[at+20]=0;fl[at+40]=0;boot();CHECK(media_ready&&g_ob_dir.count==31);
 openbadge();
 for(u32 i=0;i<sizeof fl;i++)if(!allowed(i))CHECK(fl[i]==orig[i]);
 puts("media store: all checks passed");}
'''
with tempfile.TemporaryDirectory() as d:
    d = pathlib.Path(d)
    (d / 't.c').write_text(main)
    build = ['cc', '-g', '-w', '-I', root / 'firmware', d / 't.c', '-o', d / 't']
    # Sanitizer runtimes are optional on some distros.
    if subprocess.run(build + ['-fsanitize=address,undefined'], capture_output=True).returncode:
        print('note: sanitizers unavailable')
        subprocess.run(build, check=True)
    subprocess.run([d / 't'], check=True)
