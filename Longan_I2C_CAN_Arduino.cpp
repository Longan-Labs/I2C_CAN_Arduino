#include "Longan_I2C_CAN_Arduino.h"


I2C_CAN::I2C_CAN(unsigned char __addr)
{
    IIC_ADDR = __addr;
}

void I2C_CAN::begin()
{
    Wire.begin();
}

bool I2C_CAN::writeRegister(byte reg, byte len, const byte *data)
{
    Wire.beginTransmission(IIC_ADDR);
    bool ok = Wire.write(reg) == 1;
    for (byte i = 0; ok && i < len; ++i)
        ok = Wire.write(data[i]) == 1;
    return Wire.endTransmission() == 0 && ok;
}

void I2C_CAN::IIC_CAN_SetReg(unsigned char reg, unsigned char len, unsigned char *data)
{
    writeRegister(reg, len, data);
}

void I2C_CAN::IIC_CAN_SetReg(unsigned char reg, unsigned char value)
{
    writeRegister(reg, 1, &value);
}

bool I2C_CAN::IIC_CAN_GetReg(unsigned char reg, unsigned char *data)
{
    return IIC_CAN_GetReg(reg, 1, data);
}

bool I2C_CAN::IIC_CAN_GetReg(unsigned char reg, int len, unsigned char *data)
{
    if (!data || len <= 0 || len > 255 || !writeRegister(reg, 0, NULL))
        return false;

    if (Wire.requestFrom(IIC_ADDR, (byte)len) != (byte)len)
        return false;
    for (int i = 0; i < len; ++i)
    {
        int value = Wire.read();
        if (value < 0) return false;
        data[i] = (byte)value;
    }
    return true;
}

byte I2C_CAN::begin(byte speedset)
{
    Wire.begin();
    if (!writeRegister(REG_BAUD, 1, &speedset)) return CAN_FAILINIT;
    delay(10);

    byte actual = 0;
    if (!IIC_CAN_GetReg(REG_BAUD, &actual) || actual != speedset)
        return CAN_FAILINIT;
    return CAN_OK;
}

byte I2C_CAN::init_Mask(byte num, byte ext, unsigned long ulData)       // init Masks
{
    if (num > 1) return CAN_FAIL;
    unsigned char dta[5];
    
    dta[0] = ext;
    dta[1] = 0xff & (ulData >> 24);
    dta[2] = 0xff & (ulData >> 16);
    dta[3] = 0xff & (ulData >> 8);
    dta[4] = 0xff & (ulData >> 0);
    
    unsigned char mask = (num == 0) ? REG_MASK0 : REG_MASK1;
    
    if (!writeRegister(mask, 5, dta)) return CAN_FAIL;
    delay(50);
    return CAN_OK;
}

byte I2C_CAN::init_Filt(byte num, byte ext, unsigned long ulData)       // init filters
{
    if (num > 5) return CAN_FAIL;
    unsigned char dta[5];
    
    dta[0] = ext;
    dta[1] = 0xff & (ulData >> 24);
    dta[2] = 0xff & (ulData >> 16);
    dta[3] = 0xff & (ulData >> 8);
    dta[4] = 0xff & (ulData >> 0);
    
    unsigned char filt = (7+num)*0x10;
    
    if (!writeRegister(filt, 5, dta)) return CAN_FAIL;
    delay(50);
    return CAN_OK;
}

byte I2C_CAN::sendMsgBuf(unsigned long id, byte ext, byte rtr, byte len, byte *buf)     // send buf
{
    if (len > 8 || (len && !buf)) return CAN_FAILTX;
    unsigned char dta[16] = {0};
    
    dta[0] = 0xff & (id >> 24);
    dta[1] = 0xff & (id >> 16);
    dta[2] = 0xff & (id >> 8);
    dta[3] = 0xff & (id >> 0);
    
    dta[4] = ext;
    dta[5] = rtr;
    
    dta[6] = len;
    
    for(int i=0; i<len; i++)
    {
        dta[7+i] = buf[i];
    }
    
    dta[15] = makeCheckSum(dta, 15);
    
    return writeRegister(REG_SEND, 16, dta) ? CAN_OK : CAN_FAILTX;
}

byte I2C_CAN::sendMsgBuf(unsigned long id, byte ext, byte len, byte *buf)               // send buf
{
    return sendMsgBuf(id, ext, 0, len, buf);
}

byte I2C_CAN::readMsgBuf(byte *len, byte *buf)                          // read buf
{
    return readMsgBufID(&m_ID, len, buf);
}

byte I2C_CAN::readMsgBufID(unsigned long *ID, byte *len, byte *buf)     // read buf with object ID
{
    if (!len) return 0;
    *len = 0;
    unsigned char dta[16];
    if (!ID || !buf || !IIC_CAN_GetReg(REG_RECV, 16, dta))
        return 0;
    if (dta[6] > 8 || makeCheckSum(dta, 15) != dta[15])
        return 0;

    m_ID = ((unsigned long)dta[0] << 24) | ((unsigned long)dta[1] << 16)
         | ((unsigned long)dta[2] << 8) | dta[3];
    *ID = m_ID;
    m_EXT = dta[4];
    m_RTR = dta[5];
    *len = dta[6];
    for (byte i = 0; i < *len; ++i)
        buf[i] = dta[7+i];
    return 1;
}

byte I2C_CAN::checkReceive(void)                                        // if something received
{
    unsigned char num = 0;
    
    if(IIC_CAN_GetReg(REG_DNUM, &num))
    {
        if(num > 0)
        {
            return CAN_MSGAVAIL;
        }
    }
    
    return 0;
}

byte I2C_CAN::checkError(void)                                          // if something error
{
    return 0;
}

unsigned long I2C_CAN::getCanId(void)                                   // get can id when receive
{
    return m_ID;
}

byte I2C_CAN::isRemoteRequest(void)                                     // get RR flag when receive
{
    return m_RTR;
}

byte I2C_CAN::isExtendedFrame(void)                                     // did we recieve 29bit frame?
{
    return m_EXT;
}

unsigned char I2C_CAN::makeCheckSum(unsigned char *dta, int len)
{
    unsigned long sum = 0;
    for(int i=0; i<len; i++)sum += dta[i];
    
    if(sum > 0xff)
    {
        sum = ~sum;
        sum += 1;
    }
    
    sum  = sum & 0xff;
    return sum;
}

// END FILE