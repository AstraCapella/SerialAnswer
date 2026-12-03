/*Anti Interference Frame Receiver*/
#include<stdio.h>
#include<stdint.h>
#include<string.h>
#include<stddef.h>
#include<stdlib.h>

uint8_t rx_buffer[8192];
size_t rx_len = 0;
uint8_t out_type=0;
uint8_t out_seq=0;
uint8_t out_payload_len=0;
uint8_t out_payload[64];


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

void discard_top_nbytes(uint8_t *rx_buf,size_t *rx_len,size_t n){
    if(n>rx_len){
        for(int i=0;i<rx_len;i++){
            rx_buf[i]=0;
        }
    }
    else{
        memmove(&rx_buf[0],&rx_buf[n],(size_t)(rx_len-n));
        *rx_len -= n;

    }


}
int Frame_Unpack(uint8_t *rx_buf,size_t *rx_len){
    while(*rx_len>0){
        if(*rx_len==1){
            if(rx_buf[0]==0xA5){
                return 0;
            }
            else{
                discard_top_nbytes(rx_buf,&rx_len,1);
                return 0;

            }
        }
        if(rx_buf[0]!=0xA5 || rx_buf[1]!=0x5A){
            discard_top_nbytes(rx_buf,&rx_len,1);
            continue;
        }
        if(*rx_len<6){
            return 0;
        }
        else if (*rx_len>=6)
        {
            if(rx_buf[2]!=0x03 || rx_buf[5]>64){
                discard_top_nbytes(rx_buf,&rx_len,1);
                continue;
            }
        }
        uint8_t frame_len=8+rx_buf[5];
        if(*rx_len<frame_len){
            return 0;
        }
        uint16_t res_crc = (&rx_buf[2],4+rx_buf[5]);
        uint16_t get_crc = (uint16_t)rx_buf[6+rx_buf[5]]+((uint16_t)rx_buf[7+rx_buf[5]]<<8);
        if(get_crc!=res_crc){
            discard_top_nbytes(rx_buf,&rx_len,1);
            continue;
        }
        else{

        }

        
        
    }
}