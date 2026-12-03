#include<stdio.h>
#include<stdint.h>
#include<string.h>
#include<stddef.h>
#include<stdlib.h>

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

int main(){
    float angle = 90.0f;
    uint8_t payload[4];
    memcpy(payload,&angle,4);
    uint8_t frame[128];
    int len_total=Frame_Assembler(0x20,0x29,payload,4,frame);
    for(int i=0;i<len_total;i++){
        printf("%02X ",frame[i]);
    }
    return 0;
}
