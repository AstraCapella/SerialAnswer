#define _DEFAULT_SOURCE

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
#include<math.h>

void discard_top_nbytes(uint8_t *rx_buf,size_t *rx_len,size_t n){
    if(n>=*rx_len){
        for(int i=0;i<*rx_len;i++){
            rx_buf[i]=0;
            *rx_len=0;
        }
    }
    else{
        memmove(&rx_buf[0],&rx_buf[n],(size_t)(*rx_len-n));
        *rx_len -= n;

    }


}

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

int Frame_Unpack(uint8_t *rx_buf,size_t *rx_len){
    while(*rx_len>0){
        if(*rx_len==1){
            if(rx_buf[0]==0xA5){
                return 0;
            }
            else{
                discard_top_nbytes(rx_buf,rx_len,1);
                return 0;

            }
        }
        if(rx_buf[0]!=0xA5 || rx_buf[1]!=0x5A){
            discard_top_nbytes(rx_buf,rx_len,1);
            continue;
        }
        if(*rx_len<6){
            return 0;
        }
        else if (*rx_len>=6)
        {
            if(rx_buf[2]!=0x03 || rx_buf[5]>64){
                discard_top_nbytes(rx_buf,rx_len,1);
                continue;
            }
        }
        uint8_t frame_len=8+rx_buf[5];
        if(*rx_len<frame_len){
            return 0;
        }
        uint16_t res_crc = CRC16Calc(&rx_buf[2],4+rx_buf[5]);
        uint16_t get_crc = (uint16_t)rx_buf[6+rx_buf[5]]+((uint16_t)rx_buf[7+rx_buf[5]]<<8);
        if(get_crc!=res_crc){
            discard_top_nbytes(rx_buf,rx_len,1);
            continue;
        }
        else{
            Output.out_type=rx_buf[3];
            Output.out_seq=rx_buf[4];
            Output.out_payload_len=rx_buf[5];
            memcpy(Output.out_payload,&rx_buf[6],rx_buf[5]);
            discard_top_nbytes(rx_buf,rx_len,(size_t)rx_buf[5]+8);
            return 1;
        }

        
        
    }
    return 0;
}

/*Serial port IO Test*/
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
                        if((Output.out_type==(req_type | 0x80)) || (Output.out_type==0x80 && Output.out_payload_len==3 && Output.out_payload[0]==req_type)){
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
float Normalize_Angle(float deg){
    while(deg<0.0f){
        deg+=360.0f;
    }
    while(deg>=360.0f){
        deg-=360.0f;
    }
    int tick =(int)floorf(deg*10.0f+0.5f)%3600;

    return tick/10.0f;
}
typedef struct 
{
    uint16_t sample_id;
    uint8_t raw_angle[4];
    uint16_t light[3];
}Snapshot;
Snapshot Current_Snap;

Snapshot Move_and_sample(int fd,float target_deg){
    float clean_angle=Normalize_Angle(target_deg);
    uint8_t Byte_Angle[4];
    memcpy(Byte_Angle,&clean_angle,4);
    Transciver(fd,0x20,Byte_Angle,4);
    while (1)
    {
        Transciver(fd,0x02,NULL,0);
        if(Output.out_type==0x82){
            if(Output.out_payload[16]==1){
                usleep(80000);
            }
        
        else if(Output.out_payload[16]==0){
            Current_Snap.sample_id = (uint16_t)Output.out_payload[0] | ((uint16_t)Output.out_payload[1]<<8);
            memcpy(Current_Snap.raw_angle,&Output.out_payload[2],4);
            memcpy(&Current_Snap.light[0],&Output.out_payload[10],2);
            memcpy(&Current_Snap.light[1],&Output.out_payload[12],2);
            memcpy(&Current_Snap.light[2],&Output.out_payload[14],2);
            break;

        }
    }
    
    }
return Current_Snap;
}

void Submit_Film(int fd,uint8_t ch_num){
    uint8_t Film[10];
    Film[0]=1;
    Film[1]=Current_Snap.sample_id & 0xFF;
    Film[2]=(Current_Snap.sample_id>>8) & 0xFF;
    Film[3]=ch_num;
    memcpy(&Film[4],Current_Snap.raw_angle,4);
    memcpy(&Film[8],&Current_Snap.light[ch_num-1],2);

    Transciver(fd,0x30,Film,10);


}

int main(int argc,char *argv[]){
    if(argc<2){
        return 1;
    }
    int fd = Serial_Init(argv[1]);
    Transciver(fd,0x01,NULL,0);
    uint16_t StarMap_Serial =(uint16_t)Output.out_payload[0]|((uint16_t)Output.out_payload[1]<<8);
    float init_angle[3];
    float shaft_speed;
    memcpy(&init_angle[0],&Output.out_payload[2],4);
    memcpy(&init_angle[1],&Output.out_payload[6],4);
    memcpy(&init_angle[2],&Output.out_payload[10],4);
    memcpy(&shaft_speed,&Output.out_payload[14],4);

    uint16_t threshold = (uint16_t)Output.out_payload[18]|((uint16_t)Output.out_payload[19]<<8);

    for(int ch =0;ch<3;ch++){
        Move_and_sample(fd,init_angle[ch]);
        uint16_t L0 = Current_Snap.light[ch];
        float delta =(((1000-(int) L0)/2.0f)*0.1f);
        Move_and_sample(fd,init_angle[ch]-delta);
        if(Current_Snap.light[ch]>=threshold){
            Submit_Film(fd,ch+1);
        }
        else{
            Move_and_sample(fd,init_angle[ch]+delta);
            Submit_Film(fd,ch+1);
        }
    }

    Transciver(fd,0x03,NULL,0);
    uint16_t Light1;
    uint16_t Light2;
    uint16_t Light3;
    memcpy(&Light1,&Output.out_payload[6],2);
    memcpy(&Light2,&Output.out_payload[8],2);
    memcpy(&Light3,&Output.out_payload[10],2);

    if(Light1>=threshold && Light2>=threshold && Light3>=threshold){
        Transciver(fd,0x40,NULL,0);
    }
    close(fd);

    return 0;

}
