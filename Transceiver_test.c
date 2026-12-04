#include<stdio.h>
#include<stdint.h>
#include<string.h>
#include<stddef.h>
#include<stdlib.h>
#include<fcntl.h>
#include<unistd.h>
#include<termios.h>
#include<poll.h>
#include<time.h>
#define _DEFAULT_SOURCE

/*Unpack function dependencies*/
uint8_t rx_buffer[8192];
size_t rx_len = 0;
typedef struct{
    uint8_t out_type;
    uint8_t out_seq;
    uint8_t out_payload_len;
    uint8_t out_payload[64];
}Package;
Package Output;
/*Unpack function dependencies*/

/*Serial port IO Test*/
uint16_t CRC16Calc (const uint8_t *data,size_t len){
    uint16_t crc = 0xFFFF; /*Initial CRC16 Remainer*/

    for(size_t i=0;i<len;i++){
        crc ^= ((uint16_t)data[i]<<8);
        for(int j=0;j<8;j++){
            if((crc & 0x8000)!=0){
                crc = (crc << 1) ^ 0x1021;
            }
            else{
                crc = crc << 1;
            }
        }
    } 
    return crc;
}
size_t Frame_Assembler(uint8_t type,uint8_t seq,const uint8_t *payload,uint8_t payload_len,uint8_t *out_buffer){

    out_buffer[0]=0xA5;
    out_buffer[1]=0x5A;
    out_buffer[2]=0x03;
    out_buffer[3]=type;
    out_buffer[4]=seq;
    out_buffer[5]=payload_len;
    /*前6Byte固定报头*/
    if (payload_len>0 && payload!=NULL){
        memcpy(&out_buffer[6],payload,(size_t)payload_len);
    }
    uint16_t crc_res =CRC16Calc(&out_buffer[2],(size_t)(4+payload_len));
    out_buffer[6+payload_len]= crc_res & 0xFF;
    out_buffer[7+payload_len]= (crc_res >> 8) & 0xFF;

    return 8+payload_len;



}
uint64_t get_mstime(){
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC,&ts);
    return (uint64_t)ts.tv_sec*1000 + (uint64_t)ts.tv_nsec/1000000;
}
int Serial_Init(const char *port_path){
    int fd = open(port_path,O_RDWR | O_NOCTTY | O_NONBLOCK);
    if(fd<0){
        perror("open");
        return -1;
    }
    struct termios tty;
    tcgetattr(fd,&tty);
    cfmakeraw(&tty);
    cfsetispeed(&tty,B115200);
    cfsetospeed(&tty,B115200);
    tty.c_cflag |= (CLOCAL|CREAD|CS8);
    tty.c_cflag &= ~(PARENB | CSTOPB | CRTSCTS);
    tcflush(fd,TCIOFLUSH);
    tcsetattr(fd,TCSANOW,&tty);

    return fd;
}
uint8_t cur_seq =1;
int Transciver(int fd,uint8_t req_type,const uint8_t *payload,uint8_t payload_len){
    uint8_t tx_buf[128];
    uint8_t tx_len = Frame_Assembler(req_type,cur_seq,payload,payload_len,tx_buf);
    for(int attempts=0;attempts<15;attempts++){
        write(fd,tx_buf,tx_len);
        uint64_t start_time = get_mstime();
        while(get_mstime()- start_time < 300){
            int remain = 300 - (int)(get_mstime()-start_time);
            if(remain<=0){
                break;
            }
            struct pollfd pfd;
            pfd.fd=fd;
            pfd.events = POLLIN;
            int ret = poll(&pfd,1,remain);
            if(ret>0){
                ssize_t n = read(fd, &rx_buffer[rx_len], sizeof(rx_buffer)- rx_len);
                if(n>0){
                    rx_len += n;
                    while(Frame_Unpack(rx_buffer,&rx_len)==1){
                        if(Output.out_seq!= cur_seq){
                            continue;
                        }
                        if((Output.out_type==req_type | 0x80) || (Output.out_payload_len==3 && Output.out_payload[0]==req_type)){
                            cur_seq++;
                            return 1;
                        }
                    }
                }
            }
        }
    }
    return 0;
}