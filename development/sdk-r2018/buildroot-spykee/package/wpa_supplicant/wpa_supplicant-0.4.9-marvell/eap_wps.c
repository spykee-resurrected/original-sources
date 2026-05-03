
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <syslog.h>
#include <netinet/in.h>

#include "common.h"
#include "l2_packet.h"
#include "eap_i.h"
#include "config.h"
#include "config_ssid.h"
#include "wpa_supplicant.h"
#include "wpa_supplicant_i.h"
#include "wpa.h"
#include "wpa_i.h"

#include "eapol_sm.h"

#include "eap_wps.h"
#include "marvell_wext.h"

#include <openssl/sha.h>
#include <openssl/hmac.h>
#include <openssl/evp.h>
#include <openssl/dh.h>
#include <openssl/rand.h>

struct eap_wps_data {

    SC_AP_INFO scAPinfo;
    SC_ENROLLEE_INFO scEnrolleeInfo;
    u8 SC_SourceMac[6];
    u8 SC_DestMac[6];
    u8 SC_NextRxPacket;
    u8 SC_M2DReceived;
    u8 *pin_data;
};
int pbc_done=0;

u8 is_wps_configured(struct wpa_ssid *ssid)
{
    if ((ssid->eap_methods) && (*(u8 *)(ssid->eap_methods) == EAP_TYPE_WPS))
        return 1;
    
    return 0;
}

static char *SC_NextRxPacket_str[]= {    "MRV_EAP_START",
                                         "MRV_EAP_REQUEST_Identity",
                                         "MRV_EAP_RESPONSE_Identity",
                                         "MRV_EAP_M1",
                                         "MRV_EAP_M2",
                                         "MRV_EAP_M2D",
                                         "MRV_EAP_M3",
                                         "MRV_EAP_M4",
                                         "MRV_EAP_M5",
                                         "MRV_EAP_M6",
                                         "MRV_EAP_M7",
                                         "MRV_EAP_M8",
                                         "MRV_EAP_Done",
                                         "MRV_EAP_Fail",
                                         "MRV_EAP_ACK"};

#define STATUS_SUCCESS          0   
#define STATUS_FAILURE          1
#define STATUS_IN_PROGRESS      2
#define STATUS_INVALID_BUFFER   3 
#define STATUS_WAIT_TIMEOUT     4

static u8 DH_P_VALUE[] = 
{
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xC9, 0x0F, 0xDA, 0xA2, 0x21, 0x68, 0xC2, 0x34,
    0xC4, 0xC6, 0x62, 0x8B, 0x80, 0xDC, 0x1C, 0xD1,
    0x29, 0x02, 0x4E, 0x08, 0x8A, 0x67, 0xCC, 0x74,
    0x02, 0x0B, 0xBE, 0xA6, 0x3B, 0x13, 0x9B, 0x22,
    0x51, 0x4A, 0x08, 0x79, 0x8E, 0x34, 0x04, 0xDD,
    0xEF, 0x95, 0x19, 0xB3, 0xCD, 0x3A, 0x43, 0x1B,
    0x30, 0x2B, 0x0A, 0x6D, 0xF2, 0x5F, 0x14, 0x37,
    0x4F, 0xE1, 0x35, 0x6D, 0x6D, 0x51, 0xC2, 0x45,
    0xE4, 0x85, 0xB5, 0x76, 0x62, 0x5E, 0x7E, 0xC6,
    0xF4, 0x4C, 0x42, 0xE9, 0xA6, 0x37, 0xED, 0x6B,
    0x0B, 0xFF, 0x5C, 0xB6, 0xF4, 0x06, 0xB7, 0xED,
    0xEE, 0x38, 0x6B, 0xFB, 0x5A, 0x89, 0x9F, 0xA5,
    0xAE, 0x9F, 0x24, 0x11, 0x7C, 0x4B, 0x1F, 0xE6,
    0x49, 0x28, 0x66, 0x51, 0xEC, 0xE4, 0x5B, 0x3D,
    0xC2, 0x00, 0x7C, 0xB8, 0xA1, 0x63, 0xBF, 0x05,
    0x98, 0xDA, 0x48, 0x36, 0x1C, 0x55, 0xD3, 0x9A,
    0x69, 0x16, 0x3F, 0xA8, 0xFD, 0x24, 0xCF, 0x5F,
    0x83, 0x65, 0x5D, 0x23, 0xDC, 0xA3, 0xAD, 0x96,
    0x1C, 0x62, 0xF3, 0x56, 0x20, 0x85, 0x52, 0xBB,
    0x9E, 0xD5, 0x29, 0x07, 0x70, 0x96, 0x96, 0x6D,
    0x67, 0x0C, 0x35, 0x4E, 0x4A, 0xBC, 0x98, 0x04,
    0xF1, 0x74, 0x6C, 0x08, 0xCA, 0x23, 0x73, 0x27,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

DH *DHSecret;

static void EncryptData(u8 *pPlINData, u32 PlDataINLen, u8 *pCipTxt, u8 *pKEK, u8 *IV)
{
    EVP_CIPHER_CTX ctx;
    int i, cur_len, length, out_len;

    EVP_CIPHER_CTX_init (&ctx);
    EVP_EncryptInit(&ctx, EVP_aes_128_cbc(), pKEK, IV);
    memset(&pPlINData[PlDataINLen], 0x10, 16);

    i=0;
    length = PlDataINLen+16;
    while (length > 0)
    {
        if (length > (1024-16))
            cur_len = 1024 - 16;
        else
            cur_len = length;

        EVP_EncryptUpdate(&ctx, &pCipTxt[i], &out_len, &pPlINData[i], cur_len);
        i += cur_len;
        length -= cur_len;
    }
    EVP_EncryptFinal(&ctx, &pCipTxt[i], &out_len);
    EVP_CIPHER_CTX_cleanup (&ctx);
    
}

static void DecryptData(u8 *pCipTxt,u32 CipTxtLen, u8 *pPlData, u8 *pKEK, u8 *IV)
{
    EVP_CIPHER_CTX ctx;
    int i, cur_len, length, out_len;

    EVP_CIPHER_CTX_init (&ctx);
    EVP_DecryptInit(&ctx, EVP_aes_128_cbc(), pKEK, IV);

    i=0;
    length = CipTxtLen;
    while (length > 0)
    {
        if (length > (1024-16))
            cur_len = 1024 - 16;
        else
            cur_len = length;

        EVP_DecryptUpdate(&ctx, &pPlData[i], &out_len, &pCipTxt[i], cur_len);
        i += cur_len;
        length -= cur_len;
    }
    EVP_DecryptFinal(&ctx, &pPlData[i], &out_len);
    EVP_CIPHER_CTX_cleanup (&ctx);
}


static int DeriveKey(u8 *Key, u32 Key_size, u32 TotalKeyLen, u8 *OutKey)
{
    u8 Mac[SHA256_DIGEST_LENGTH];
    u32  MacSize=SHA256_DIGEST_LENGTH;
    u8 Msg[100];
    u32 iterations = ((TotalKeyLen/8) + SHA256_DIGEST_LENGTH - 1)/SHA256_DIGEST_LENGTH;
    u8 *pKeyAdd=OutKey, *pKeyEndAdd=OutKey+TotalKeyLen/8;
    u32 i, len;

    for(i=1; i< (iterations+1); i++)
    {
        sprintf((s8 *)Msg,"%c%c%c%cWi-Fi Easy and Secure Key Derivation%c%c%c%c",
                 0x00,0x00,0x00,i,
                 0x00,0x00,TotalKeyLen/0x100,TotalKeyLen%0x100);
        HMAC(EVP_sha256(), Key, Key_size, Msg, 44, Mac, &len);

        if((pKeyAdd + MacSize) < pKeyEndAdd )
        {
            memcpy(pKeyAdd, Mac, MacSize); 
            pKeyAdd+=MacSize;
        }
        else
        {
            memcpy(pKeyAdd, Mac, (u32)pKeyEndAdd-(u32)pKeyAdd); 
            return 0;
        }

    }
    return 1;
}

static u8 wps_compute_checksum(u32 pin) 
{
    u32 accum=0;
    int digit;

    pin*=10;
    accum += 3*((pin/10000000)%10);
    accum += 1*((pin/1000000)%10);
    accum += 3*((pin/100000)%10);
    accum += 1*((pin/10000)%10);
    accum += 3*((pin/1000)%10);
    accum += 1*((pin/100)%10);
    accum += 3*((pin/10)%10);

    digit=(accum%10);
    return (10-digit)%10;

}

static u32 wps_pin_calculate(void)
{   
    u32 pin;
    srand((u32)time(NULL));
    pin= rand() % 1000;
    if(pin < 100)
        pin+=100;
    pin= pin*1000+ rand() % 1000;
    pin= pin*10+ rand() % 10;
    pin = pin*10 + wps_compute_checksum(pin);
    
    return (pin);    
}

u8 wps_validate_checksum(u32 pin)
{
    u32 accum=0;
    wpa_printf(MSG_DEBUG, "### pin=%d", pin);
    accum += 3 * ((pin/10000000) % 10);
    accum += 1 * ((pin/1000000) % 10);
    accum += 3 * ((pin/100000) % 10);
    accum += 1 * ((pin/10000) % 10);
    accum += 3 * ((pin/1000) % 10);
    accum += 1 * ((pin/100) % 10);
    accum += 3 * ((pin/10) % 10);
    accum += 1 * ((pin/1) % 10);

    wpa_printf(MSG_DEBUG, "### accum=%d", accum);
    return (0 == (accum % 10));
}

u8 *wps_add_attrib(u8 *msg, u16 attribType, u8 *attribData, u16 attribLen)
{
    SIMPLE_CONFIG_TLV *pBuf = NULL;
    int len = sizeof(SIMPLE_CONFIG_TLV) + attribLen;
    pBuf = malloc(len);

    /* Construct temp TLV tuple */
    pBuf->AttributeType = htons(attribType);
    pBuf->DataLength = htons(attribLen);
    memcpy(pBuf->DATA, attribData, attribLen);
   
    /* copy it */
    memcpy(msg, pBuf, len);
    
    if (pBuf)
        free (pBuf);
    
    return msg + len;
}


int eap_wps_parse_eap(struct eap_sm *sm, u8 MessageType, u8 *Buf,  u32 nSize)
{
    struct eap_wps_data *wps_data = (struct eap_wps_data *)(sm->eap_method_priv);
    int nStatus=STATUS_SUCCESS;
    PSIMPLE_CONFIG_TLV pSC_TLV;
    u8 *pLastB;
    u16  AttributeType;   
    u16  DataLength;
    u8 TESTM=0;

    wpa_printf(MSG_DEBUG, "%s: MessageType=%d, nSize=%d\n", __FUNCTION__, MessageType, nSize);

    pSC_TLV = (PSIMPLE_CONFIG_TLV)(Buf + sizeof(struct eap_hdr) + 1 + sizeof(struct wps_msg_hdr));
    pLastB=Buf+nSize;

    while((unsigned int)pSC_TLV < (unsigned int)pLastB)
    {
        GET_ATTRIBUTE(pSC_TLV, AttributeType);
        GET_LENGTH(pSC_TLV, DataLength);

        //printf("attribute=%#04x, len=%d\n", AttributeType, DataLength);
        switch(AttributeType)
        {
            case SC_Version:
                wps_data->scAPinfo.Version[0]=pSC_TLV->DATA[0];
                break;
            case SC_Message_Type:
                if(pSC_TLV->DATA[0]==8)
                    TESTM =1;                   
                if(MessageType != pSC_TLV->DATA[0])
                    nStatus=STATUS_FAILURE;
                break;
            case SC_Enrollee_Nonce:
                memcpy(wps_data->scAPinfo.EnrolleeNonce, pSC_TLV->DATA, 16);
                break;
            case SC_Registrar_Nonce:    
                memcpy(wps_data->scAPinfo.RegistrarNonce, pSC_TLV->DATA, 16);
                break;
            case SC_UUID_R:
                memcpy(wps_data->scAPinfo.UUID_R, pSC_TLV->DATA, 16);
                break;
            case SC_Public_Key:
                memcpy(wps_data->scAPinfo.PublicKey, pSC_TLV->DATA, 192);
                break;
            case SC_R_Hash1:
                memcpy(wps_data->scAPinfo.R_HASH1, pSC_TLV->DATA, 32);
                break;
            case SC_R_Hash2:
                memcpy(wps_data->scAPinfo.R_HASH2, pSC_TLV->DATA, 32);
                break;
            case SC_Encrypted_Settings:
                {
                    memcpy(wps_data->scAPinfo.IV, pSC_TLV->DATA, 16);                
                    wps_data->scAPinfo.EncryptedDataLen=DataLength;
                    wps_data->scAPinfo.EncryptedDataLen-=16;
                    memcpy(wps_data->scAPinfo.EncryptedData, &pSC_TLV->DATA[16], wps_data->scAPinfo.EncryptedDataLen);
                    
                    switch(MessageType)
                    {
                        case WPS_MESSAGE_TYPE_M4:
                        case WPS_MESSAGE_TYPE_M6:
                        case WPS_MESSAGE_TYPE_M8:
                        {
                            PSIMPLE_CONFIG_TLV pRD =(PSIMPLE_CONFIG_TLV)(wps_data->scAPinfo.WrapRawData); 

                            memset(wps_data->scAPinfo.WrapRawData, 0x00, sizeof(wps_data->scAPinfo.WrapRawData));
                            DecryptData(wps_data->scAPinfo.EncryptedData, wps_data->scAPinfo.EncryptedDataLen, 
                               wps_data->scAPinfo.WrapRawData, wps_data->scEnrolleeInfo.KeyWrapKey, wps_data->scAPinfo.IV);

                            while(((u8 *)pRD-wps_data->scAPinfo.WrapRawData) < (wps_data->scAPinfo.EncryptedDataLen-16)) {
                                int TYPE;
                                int LEN;
                                GET_ATTRIBUTE(pRD, TYPE);
                                GET_LENGTH(pRD, LEN);
                                wpa_printf(MSG_DEBUG, "type: %#04x, len=%d\n", TYPE, LEN);
                                switch(TYPE) {
                                    case SC_R_SNonce1:
                                        memcpy(wps_data->scAPinfo.R_S1,pRD->DATA,16);
                                        break;
                                    case SC_R_SNonce2:
                                        memcpy(wps_data->scAPinfo.R_S2,pRD->DATA,16);
                                        break;
                                    case SC_Key_Wrap_Authenticator:
                                        memcpy(wps_data->scAPinfo.Key_Wrap_Authenticator,pRD->DATA,8);
                                        break;
                                    case SC_Credential:
                                    { 
                                        PSIMPLE_CONFIG_TLV pCre =(PSIMPLE_CONFIG_TLV)(pRD->DATA); 
                                        while(((u8 *)pCre - pRD->DATA) <  LEN) {
                                            int CreType;
                                            int CreLen;
                                            GET_ATTRIBUTE(pCre, CreType);
                                            GET_LENGTH(pCre, CreLen);
                                            wpa_printf(MSG_DEBUG, "CreType: %#04x, CreLen=%d\n", CreType, CreLen);
                                            switch(CreType) {
                                            case SC_Network_Index:
                                                    memcpy(wps_data->scAPinfo.Network_Index, pCre->DATA, CreLen);
                                                    wpa_printf(MSG_DEBUG, "%s: SC_Network_Index=0x%x",
                                                        __FUNCTION__, wps_data->scAPinfo.Network_Index[0]);
                                                    break;
                                            case SC_SSID:
                                                    memset(wps_data->scAPinfo.SSID, 0x00, sizeof(wps_data->scAPinfo.SSID));
                                                    memcpy(wps_data->scAPinfo.SSID, pCre->DATA, CreLen);
                                                    wpa_printf(MSG_DEBUG, "%s: SC_SSID=%s (len=%d)",
                                                        __FUNCTION__, wps_data->scAPinfo.SSID, strlen(wps_data->scAPinfo.SSID));
                                                    break;
                                            case SC_Authentication_Type:
                                                    memcpy(wps_data->scAPinfo.Authentication_Type, pCre->DATA, CreLen); 
                                                    wpa_printf(MSG_DEBUG, "%s: SC_Authentication_Type=%x %x", __FUNCTION__, 
                                                        wps_data->scAPinfo.Authentication_Type[0], wps_data->scAPinfo.Authentication_Type[1]);
                                                    break;
                                            case SC_Encryption_Type:
                                                    memcpy(wps_data->scAPinfo.Encryption_Type, pCre->DATA, CreLen); 
                                                    wpa_printf(MSG_DEBUG, "%s: SC_Encryption_Type=%x %x", __FUNCTION__, 
                                                        wps_data->scAPinfo.Encryption_Type[0], wps_data->scAPinfo.Encryption_Type[1]);
                                                    break;
                                            case SC_Network_Key_Index:
                                                    memcpy(wps_data->scAPinfo.Network_Key_Index, pCre->DATA, CreLen);
                                                    wpa_printf(MSG_DEBUG, "%s: SC_Network_Key_Index=0x%x",
                                                        __FUNCTION__, wps_data->scAPinfo.Network_Key_Index[0]);
                                                    break;
                                            case SC_Network_Key:
                                                    memset(wps_data->scAPinfo.Network_Key, 0x00, sizeof(wps_data->scAPinfo.Network_Key));
                                                    memcpy(wps_data->scAPinfo.Network_Key,pCre->DATA,CreLen); 
                                                    wps_data->scAPinfo.Network_Key_Len=CreLen;
                                                    wpa_printf(MSG_DEBUG, "%s: Network_Key=%s (len=%d)", __FUNCTION__,
                                                        wps_data->scAPinfo.Network_Key, wps_data->scAPinfo.Network_Key_Len);
                                                    break;
                                            case SC_MAC_Address:
                                                    memcpy(wps_data->scAPinfo.MAC_Address, pCre->DATA,CreLen); 
                                                    wpa_printf(MSG_DEBUG, "%s: SC_MAC_Address="MACSTR,
                                                        __FUNCTION__, MAC2STR(wps_data->scAPinfo.MAC_Address));
                                                    break;
                                            }
                                            pCre=(PSIMPLE_CONFIG_TLV)((u8 *)pCre+CreLen+4);
                                        }
                                    }
                                        
                                        break;
                                    case SC_New_Password:
                                        memcpy(wps_data->scAPinfo.NewPassword,pRD->DATA,LEN);
                                        break;
                                    case SC_Device_Password_ID:
                                        memcpy(wps_data->scAPinfo.DevicePasswordID,pRD->DATA,LEN);
                                        break;
                                }   
                                pRD=(PSIMPLE_CONFIG_TLV)((u8 *)pRD+LEN+4);
                            }   
                        }
                        break;
                    }
                }
                break;
            case SC_Authenticator:
                memcpy(wps_data->scAPinfo.Authenticator, pSC_TLV->DATA, 8);
                break;
            case SC_Authentication_TypeFlags:
                memcpy(wps_data->scAPinfo.AutthenticationTypeFlag, pSC_TLV->DATA, 2);
                break;
            case SC_Encryption_Type_Flags:
                memcpy(wps_data->scAPinfo.EncryptionTypeTypeFlag, pSC_TLV->DATA, 2);
                break;
            case SC_Connection_TypeFlags:
                memcpy(wps_data->scAPinfo.ConnectionTypeTypeFlag, pSC_TLV->DATA, 1);
                break;
            case SC_Config_Methods:
                memcpy(wps_data->scAPinfo.ConfigMethods, pSC_TLV->DATA, 2);
                break;
            case SC_Manufacturer:
                memcpy(wps_data->scAPinfo.Manufacturer, pSC_TLV->DATA, 64);
                break;
            case SC_Model_Name:
                memcpy(wps_data->scAPinfo.ModelName, pSC_TLV->DATA, 32);
                break;
            case SC_Model_Number:
                memcpy(wps_data->scAPinfo.ModelNumber, pSC_TLV->DATA, 32);
                break;
            case SC_Serial_Number:
                memcpy(wps_data->scAPinfo.SerialNumber, pSC_TLV->DATA, 32);
                break;
            case SC_Primary_Device_Type:                
                memcpy(wps_data->scAPinfo.PrimaryDeviceType, pSC_TLV->DATA, 8);                
                break;
            case SC_Device_Name:
                memcpy(wps_data->scAPinfo.DeviceName, pSC_TLV->DATA, 32);
                break;
            case SC_RF_Band:
                memcpy(wps_data->scAPinfo.RfBands, pSC_TLV->DATA, 1);
                break;
            case SC_Association_State:
                memcpy(wps_data->scAPinfo.AssociationState, pSC_TLV->DATA, 2);
                break;
            case SC_Configuration_Error:
                memcpy(wps_data->scAPinfo.ConfigurationError, pSC_TLV->DATA, 2);
                break;
            case SC_Device_Password_ID:
                memcpy(wps_data->scAPinfo.DevicePasswordID, pSC_TLV->DATA, 2);
                break;
            case SC_OS_Version:
                memcpy(wps_data->scAPinfo.OSVersion, pSC_TLV->DATA, 4);
                break;
            default: //nStatus=STATUS_FAILURE;
                wpa_printf(MSG_DEBUG, "%s unknown attri %#04x", __FUNCTION__, AttributeType);
                break;
        }
        pSC_TLV = (PSIMPLE_CONFIG_TLV)((u8 *)pSC_TLV + DataLength + 4); //(pSC_TLV->DataLength) AttributeType 2B + DataLength 2B
    
    }

    wpa_printf(MSG_DEBUG, "%s: nStatus=%d", __FUNCTION__, nStatus);
    return nStatus;

}

u8 *eap_wps_build_message(struct eap_sm *sm, u8 msg_id, u8 id, u8 *pInData, u32 nInDataSize, size_t *respDataLen)
{
    struct eap_wps_data *wps_data = (struct eap_wps_data *)(sm->eap_method_priv);
    struct eap_hdr *resp, *resp_tmp;
    struct wps_msg_hdr *wps_hdr;
    u8 *pos;
    u8 val_B = 0;
    u16 val_2B = 0;
    u32 val_4B = 0;
    PRIMARY_DEVICE_TYPE primary_dev_type;
    int len;
    u8 Message[38]; //N1 16B+ MAC 6B + N2 16B = 38B
    u32 AgreedKeyLen;
    u8 DHKey[SHA256_DIGEST_LENGTH];        
    u8 KDK[SHA256_DIGEST_LENGTH];
    u8 Mac[SHA256_DIGEST_LENGTH];
    u8 AKE_Key[640/8];
    u32  AKE_KeyBits=640;
    u8 RawPSK[32],PSK1[16], PSK2[16];
    u8 HashArgu[416]; //ES1 16B + PSK1 16B + PKE 192B + PKR 192B
    u8 HASH[32];
    u8 AutheRaw[1000];
    u32 start_pos, offset;
    u8 buf[512]={0};  /* tmp buf for response message */
    u8 KWA[SHA256_DIGEST_LENGTH];
    u8 CipherData[0x200+0x10];
    u8 PlainData[0x200];
    u8 *pData;
    BIGNUM *bn_pub_key_peer;
    unsigned int gen;
            
    resp_tmp = (struct eap_hdr *)buf;
    start_pos = (u32)resp_tmp;

    resp_tmp->code = EAP_CODE_RESPONSE;
    resp_tmp->identifier = id;
    pos = (u8 *) (resp_tmp + 1);
    *pos++ = EAP_TYPE_WPS; /* Type */

    /* message data */
    wps_hdr = (struct wps_msg_hdr *)pos;

    switch (msg_id)
    {
        case MRV_EAP_Fail:
            syslog(LOG_INFO, " ===> WPS: building EAP Fail message <===\n");
            wpa_printf(MSG_DEBUG, "%s: building EAP Fail message.", __FUNCTION__);
            resp_tmp->code = EAP_CODE_FAILURE;
            break;
            
        case MRV_EAP_M1:
            syslog(LOG_INFO, " ===> WPS: building EAP M1 message <===\n");
            wpa_printf(MSG_DEBUG, "%s: building EAP M1 message.", __FUNCTION__);

            WPS_MSG_HEADER_SETUP(wps_hdr, WPS_MSG, 0);
            pos+=sizeof(struct wps_msg_hdr);
            
            /* Version */
            val_B = MVWPS_WPS_VERSION;
            pos = wps_add_attrib(pos, SC_Version, &val_B, 1);

            /* Message Type */
            val_B = WPS_MESSAGE_TYPE_M1;
            pos = wps_add_attrib(pos, SC_Message_Type, &val_B, 1); 

            /* UUID-E */
            memcpy(wps_data->scEnrolleeInfo.UUID_E, MVWPS_ENROLLEE_UUID, 16); 
            pos = wps_add_attrib(pos, SC_UUID_E, wps_data->scEnrolleeInfo.UUID_E, sizeof(wps_data->scEnrolleeInfo.UUID_E));

            /* MAC Address */
            memcpy(wps_data->scEnrolleeInfo.MacAddr, wps_data->SC_SourceMac, sizeof(wps_data->SC_SourceMac));
            pos = wps_add_attrib(pos, SC_MAC_Address, wps_data->scEnrolleeInfo.MacAddr, sizeof(wps_data->scEnrolleeInfo.MacAddr));               

            /* Enrollee Nonce */
            RAND_bytes(wps_data->scEnrolleeInfo.EnrolleeNonce, 16);  /* 128 bits */
            pos = wps_add_attrib(pos, SC_Enrollee_Nonce, wps_data->scEnrolleeInfo.EnrolleeNonce, sizeof(wps_data->scEnrolleeInfo.EnrolleeNonce));  
                                
            /* Public Key */
            BN_bin2bn(DH_P_VALUE, 192, DHSecret->p); 
            gen = htonl(DH_GENERATOR_2);
            BN_bin2bn((unsigned char *)&gen, 4, DHSecret->g);
            if (DH_generate_key(DHSecret) == 0)
                wpa_printf(MSG_DEBUG, "DH_generate_key failed."); 
            if (BN_bn2bin(DHSecret->pub_key, wps_data->scEnrolleeInfo.PublicKey) == 0)
                wpa_printf(MSG_DEBUG, "pub_key failed."); 

            pos = wps_add_attrib(pos, SC_Public_Key, wps_data->scEnrolleeInfo.PublicKey, 192);  

            /* Authentication Type Flags */
            val_2B = htons(WPS_AUTH_TYPE_OPEN | WPS_AUTH_TYPE_WPAPSK | WPS_AUTH_TYPE_SHARED | WPS_AUTH_TYPE_WPA | WPS_AUTH_TYPE_WPA2 | WPS_AUTH_TYPE_WPA2PSK);
            pos = wps_add_attrib(pos, SC_Authentication_TypeFlags, (u8 *)&val_2B, sizeof(val_2B));

            /* Encryption Type Flags */
            val_2B = htons(WPS_ENC_TYPE_NONE | WPS_ENC_TYPE_WEP | WPS_ENC_TYPE_TKIP | WPS_ENC_TYPE_AES);
            pos = wps_add_attrib(pos, SC_Encryption_Type_Flags, (u8 *)&val_2B, sizeof(val_2B));

            /* Connection Type Flags */
            val_B = 0x01;
            pos = wps_add_attrib(pos, SC_Connection_TypeFlags, &val_B, sizeof(val_B));     

            /* Config Methods */
            val_2B = htons(0x0008);
            pos = wps_add_attrib(pos, SC_Config_Methods, (u8 *)&val_2B, sizeof(val_2B));

            /* Simple Config State */
            val_B = 0x01;
            pos = wps_add_attrib(pos, SC_Simple_Config_State, &val_B, sizeof(val_B));     

            /* Manufacturer */
            pos = wps_add_attrib(pos, SC_Manufacturer, MVWPS_WPS_MANUFACTURER, strlen(MVWPS_WPS_MANUFACTURER));

            /* Model Name */
            pos = wps_add_attrib(pos, SC_Model_Name, MVWPS_WPS_MODEL_NAME, strlen(MVWPS_WPS_MODEL_NAME));

            /* Model Number */
            pos = wps_add_attrib(pos, SC_Model_Number, MVWPS_WPS_MODEL_NUMBER, strlen(MVWPS_WPS_MODEL_NUMBER));

            /* Serial Number #15 */
            pos = wps_add_attrib(pos, SC_Serial_Number, MVWPS_WPS_SERIAL_NUMBER, strlen(MVWPS_WPS_SERIAL_NUMBER));

            /* Primary Device Type */
            primary_dev_type.categoryId = htons(WPS_DEVICE_TYPE_CAT_PRINTER);
            primary_dev_type.oui[0] = 0x00;
            primary_dev_type.oui[1] = 0x50;
            primary_dev_type.oui[2] = 0x43;
            primary_dev_type.oui[3] = 0x01;
            primary_dev_type.subCategoryId = htons(WPS_DEVICE_TYPE_SUB_CAT_PRTR_PRINTER);
            pos = wps_add_attrib(pos, SC_Primary_Device_Type, (u8 *)&primary_dev_type, sizeof(primary_dev_type));

            /* Device Name */
            pos = wps_add_attrib(pos, SC_Device_Name, MVWPS_WPS_DEVICE_NAME, strlen(MVWPS_WPS_DEVICE_NAME));

            /* RF Bands */
            val_B = WPS_RFBAND_24GHZ;
            pos = wps_add_attrib(pos, SC_RF_Band, &val_B, sizeof(val_B));  

            /* Association State */
            val_2B = htons(0x0000);
            pos = wps_add_attrib(pos, SC_Association_State, (u8 *)&val_2B, sizeof(val_2B));

            /* Device Password ID */
            if( memcmp(wps_data->scEnrolleeInfo.PIN, "00000000", 8)==0 )
                val_2B = htons(WPS_DEVICEPWDID_PUSH_BTN);
            else
                val_2B = htons(WPS_DEVICEPWDID_DEFAULT);
            pos = wps_add_attrib(pos, SC_Device_Password_ID, (u8 *)&val_2B, sizeof(val_2B));

            /* Configuration Error */
            val_2B = htons(0x0000);
            pos = wps_add_attrib(pos, SC_Configuration_Error, (u8 *)&val_2B, sizeof(val_2B));

            /* OS Version */
            val_4B = htonl(0xFFFFFFFF);
            pos = wps_add_attrib(pos, SC_OS_Version, (u8 *)&val_4B, sizeof(val_4B));
            break;

        case MRV_EAP_M3:
            syslog(LOG_INFO, " ===> WPS: building EAP M3 message <===\n");
            wpa_printf(MSG_DEBUG, "%s: building EAP M3 message.", __FUNCTION__);

            /* KDK generation */
            bn_pub_key_peer = BN_new();
            BN_bin2bn(wps_data->scAPinfo.PublicKey, 192, bn_pub_key_peer);
            AgreedKeyLen = DH_compute_key(wps_data->scEnrolleeInfo.AgreedKey, bn_pub_key_peer, DHSecret);
            BN_free(bn_pub_key_peer);

            SHA256(wps_data->scEnrolleeInfo.AgreedKey, AgreedKeyLen, DHKey);

            memcpy(Message, wps_data->scEnrolleeInfo.EnrolleeNonce, sizeof(wps_data->scEnrolleeInfo.EnrolleeNonce));
            memcpy(Message+16, wps_data->scEnrolleeInfo.MacAddr, sizeof(wps_data->scEnrolleeInfo.MacAddr));
            memcpy(Message+16+6, wps_data->scAPinfo.RegistrarNonce, sizeof(wps_data->scAPinfo.RegistrarNonce));

            HMAC(EVP_sha256(), DHKey, 32, Message, sizeof(Message), KDK, &len);

            /* Derivation of AuthKey, KeyWrapKey, and EMSK */
            DeriveKey(KDK, SHA256_DIGEST_LENGTH, AKE_KeyBits, AKE_Key );
            
            memcpy(wps_data->scEnrolleeInfo.AuthKey, AKE_Key, 32);
            memcpy(wps_data->scEnrolleeInfo.KeyWrapKey, AKE_Key + 32, 16);
            memcpy(wps_data->scEnrolleeInfo.EMSK, AKE_Key + 32 + 16, 32);

            /* PSK1 and PSK2 generation */
            HMAC(EVP_sha256(), wps_data->scEnrolleeInfo.AuthKey, 32, 
                                          wps_data->scEnrolleeInfo.PIN, wps_data->scEnrolleeInfo.PINLen/2, 
                                          RawPSK, &len);

            memcpy(PSK1, RawPSK, 16);   //Only get 16B=128b (1st half)

            HMAC(EVP_sha256(), wps_data->scEnrolleeInfo.AuthKey, 32,
                                          &wps_data->scEnrolleeInfo.PIN[wps_data->scEnrolleeInfo.PINLen/2], wps_data->scEnrolleeInfo.PINLen/2,
                                          RawPSK, &len);

            memcpy(PSK2, RawPSK, 16);  //Only get 16B=128b (2nd half)

            RAND_bytes(wps_data->scEnrolleeInfo.E_S1, 16);
            RAND_bytes(wps_data->scEnrolleeInfo.E_S2, 16);

            /* E-Hash1 and E-Hash2 generation */
            memcpy(HashArgu, wps_data->scEnrolleeInfo.E_S1, 16); 
            memcpy(&HashArgu[16], PSK1, 16); 
            memcpy(&HashArgu[32], wps_data->scEnrolleeInfo.PublicKey, 192);
            memcpy(&HashArgu[224], wps_data->scAPinfo.PublicKey, 192);   
            HMAC(EVP_sha256(), wps_data->scEnrolleeInfo.AuthKey, 32, HashArgu, 416, HASH, &len);
            memcpy(wps_data->scEnrolleeInfo.E_HASH1, HASH, 32); 

            memcpy(HashArgu, wps_data->scEnrolleeInfo.E_S2, 16); 
            memcpy(&HashArgu[16], PSK2, 16); 
            memcpy(&HashArgu[32], wps_data->scEnrolleeInfo.PublicKey, 192); 
            memcpy(&HashArgu[224], wps_data->scAPinfo.PublicKey, 192); 
            HMAC(EVP_sha256(), wps_data->scEnrolleeInfo.AuthKey, 32, HashArgu, 416, HASH, &len);
            memcpy(wps_data->scEnrolleeInfo.E_HASH2, HASH, 32); 

            /* Assemble the message */
            WPS_MSG_HEADER_SETUP(wps_hdr, WPS_MSG, 0);
            pos+=sizeof(struct wps_msg_hdr);
            
            /* Version */
            val_B = MVWPS_WPS_VERSION;
            pos = wps_add_attrib(pos, SC_Version, &val_B, 1);

            /* Message Type */
            val_B = WPS_MESSAGE_TYPE_M3;
            pos = wps_add_attrib(pos, SC_Message_Type, &val_B, 1); 

            /* Registrar Nonce */
            pos = wps_add_attrib(pos, SC_Registrar_Nonce, wps_data->scAPinfo.RegistrarNonce, sizeof(wps_data->scAPinfo.RegistrarNonce));  

            /* E-Hash1 */
            pos = wps_add_attrib(pos, SC_E_Hash1, wps_data->scEnrolleeInfo.E_HASH1, sizeof(wps_data->scEnrolleeInfo.E_HASH1));  

            /* E-Hash2 */
            pos = wps_add_attrib(pos, SC_E_Hash2, wps_data->scEnrolleeInfo.E_HASH2, sizeof(wps_data->scEnrolleeInfo.E_HASH2));  

            // M2||M3*
            offset = sizeof(struct eap_hdr) + 1 + sizeof(struct wps_msg_hdr);
            memcpy(AutheRaw, pInData+offset, nInDataSize-offset); 
            memcpy(&AutheRaw[nInDataSize-offset], (u8 *)(start_pos+offset), (size_t)(pos-start_pos-offset));

            //HMAC(M2||M3*)
            /* Authenticator */
            HMAC(EVP_sha256(), wps_data->scEnrolleeInfo.AuthKey, 32, 
                                            AutheRaw, (size_t)((nInDataSize-offset)+(pos-start_pos-offset)), Mac, &len);

            pos = wps_add_attrib(pos, SC_Authenticator, Mac, 8);  
            break;

        case MRV_EAP_M5:
            syslog(LOG_INFO, " ===> WPS: building EAP M5 message <===\n");
            wpa_printf(MSG_DEBUG, "%s: building EAP M5 message.", __FUNCTION__);
            
            WPS_MSG_HEADER_SETUP(wps_hdr, WPS_MSG, 0);
            pos+=sizeof(struct wps_msg_hdr);
            
            /* Version */
            val_B = MVWPS_WPS_VERSION;
            pos = wps_add_attrib(pos, SC_Version, &val_B, 1);

            /* Message Type */           
            val_B = WPS_MESSAGE_TYPE_M5;
            pos = wps_add_attrib(pos, SC_Message_Type, &val_B, 1); 

            /* Registrar Nonce */
            pos = wps_add_attrib(pos, SC_Registrar_Nonce, wps_data->scAPinfo.RegistrarNonce, sizeof(wps_data->scAPinfo.RegistrarNonce));  
                                
            // ------Encrypt Data----------------- 
            pData=PlainData;
            memset(PlainData, 0x00, sizeof(PlainData));
            memset(CipherData, 0x00, sizeof(CipherData));

            pData = wps_add_attrib(pData, SC_E_SNonce1, wps_data->scEnrolleeInfo.E_S1, sizeof(wps_data->scEnrolleeInfo.E_S1));
            HMAC(EVP_sha256(), wps_data->scEnrolleeInfo.AuthKey, 32, PlainData, 20, KWA, &len);
            pData = wps_add_attrib(pData, SC_Key_Wrap_Authenticator, KWA, 8);  
            RAND_bytes(wps_data->scEnrolleeInfo.IV, 16);

            EncryptData(PlainData,  pData-PlainData, CipherData+16, wps_data->scEnrolleeInfo.KeyWrapKey, wps_data->scEnrolleeInfo.IV);

            memcpy(CipherData, wps_data->scEnrolleeInfo.IV, 16);                
            pos = wps_add_attrib(pos, SC_Encrypted_Settings, CipherData, 16+pData-PlainData+16);
            // ------Encrypt Data----------------- 
       
            // M4||M5*
            offset = sizeof(struct eap_hdr) + 1 + sizeof(struct wps_msg_hdr);
            memcpy(AutheRaw, pInData+offset, nInDataSize-offset);        
            memcpy(&AutheRaw[nInDataSize-offset], (u8 *)(start_pos+offset), (size_t)(pos-start_pos-offset));

            //HMAC(M4||M5*)
            HMAC(EVP_sha256(), wps_data->scEnrolleeInfo.AuthKey, 32,
                                            AutheRaw, (size_t)((nInDataSize-offset)+(pos-start_pos-offset)), Mac, &len);

            pos = wps_add_attrib(pos, SC_Authenticator, Mac, 8);  
            break;

        case MRV_EAP_M7:
            syslog(LOG_INFO, " ===> WPS: building EAP M7 message <===\n");
            wpa_printf(MSG_DEBUG, "%s: building EAP M7 message.", __FUNCTION__);
            
            WPS_MSG_HEADER_SETUP(wps_hdr, WPS_MSG, 0);
            pos+=sizeof(struct wps_msg_hdr);

            /* Version */
            val_B = MVWPS_WPS_VERSION;
            pos = wps_add_attrib(pos, SC_Version, &val_B, 1);

            /* Message Type */           
            val_B = WPS_MESSAGE_TYPE_M7;
            pos = wps_add_attrib(pos, SC_Message_Type, &val_B, 1); 

            /* Registrar Nonce */
            pos = wps_add_attrib(pos, SC_Registrar_Nonce, wps_data->scAPinfo.RegistrarNonce, sizeof(wps_data->scAPinfo.RegistrarNonce));  
                                        
            // ------Encrypt Data----------------- 
            pData=PlainData;
            memset(PlainData, 0x00,sizeof(PlainData));
            memset(CipherData, 0x00, sizeof(CipherData));

            pData = wps_add_attrib(pData, SC_E_SNonce2, wps_data->scEnrolleeInfo.E_S2, sizeof(wps_data->scEnrolleeInfo.E_S2));  
            HMAC(EVP_sha256(), wps_data->scEnrolleeInfo.AuthKey, 32, PlainData, 20, KWA, &len);
            pData = wps_add_attrib(pData, SC_Key_Wrap_Authenticator, KWA, 8);  
            RAND_bytes(wps_data->scEnrolleeInfo.IV, 16);

            EncryptData(PlainData,  pData-PlainData, CipherData+16, wps_data->scEnrolleeInfo.KeyWrapKey, wps_data->scEnrolleeInfo.IV);

            memcpy(CipherData, wps_data->scEnrolleeInfo.IV, 16);                
            pos = wps_add_attrib(pos, SC_Encrypted_Settings, CipherData, 16+pData-PlainData+16);          
            // ------Encrypt Data----------------- 
            
            // M6||M7*
            offset = sizeof(struct eap_hdr) + 1 + sizeof(struct wps_msg_hdr);
            memcpy(AutheRaw, pInData+offset, nInDataSize-offset);        
            memcpy(&AutheRaw[nInDataSize-offset], (u8 *)(start_pos+offset), (size_t)(pos-start_pos-offset));

            //HMAC(M6||M7*)
            HMAC(EVP_sha256(), wps_data->scEnrolleeInfo.AuthKey, 32, 
                                            AutheRaw, (size_t)((nInDataSize-offset)+(pos-start_pos-offset)), Mac, &len);

            pos = wps_add_attrib(pos, SC_Authenticator, Mac, 8);  
            break;

        case MRV_EAP_Done:
            syslog(LOG_INFO, " ===> WPS: building EAP Done message <===\n");
            wpa_printf(MSG_DEBUG, "%s: building EAP Done message.", __FUNCTION__);

            WPS_MSG_HEADER_SETUP(wps_hdr, WPS_Done, 0);
            pos+=sizeof(struct wps_msg_hdr);

            /* Version */
            val_B = MVWPS_WPS_VERSION;
            pos = wps_add_attrib(pos, SC_Version, &val_B, 1);

            /* Message Type */            
            val_B = WPS_MESSAGE_TYPE_DONE;
            pos = wps_add_attrib(pos, SC_Message_Type, &val_B, 1); 

            /* Enrollee Nonce */
            pos = wps_add_attrib(pos, SC_Enrollee_Nonce, wps_data->scEnrolleeInfo.EnrolleeNonce, sizeof(wps_data->scEnrolleeInfo.EnrolleeNonce));  

            /* Registrar Nonce */
            pos = wps_add_attrib(pos, SC_Registrar_Nonce, wps_data->scAPinfo.RegistrarNonce, sizeof(wps_data->scAPinfo.RegistrarNonce));  
            break;

        case MRV_EAP_ACK:
            syslog(LOG_INFO, " ===> WPS: building EAP ACK message <===\n");
            wpa_printf(MSG_DEBUG, "%s: building EAP ACK message.", __FUNCTION__);
            
            WPS_MSG_HEADER_SETUP(wps_hdr, WPS_ACK, 0);
            pos+=sizeof(struct wps_msg_hdr);

            /* Version */
            val_B = MVWPS_WPS_VERSION;
            pos = wps_add_attrib(pos, SC_Version, &val_B, 1);

            /* Message Type */            
            val_B = WPS_MESSAGE_TYPE_ACK;
            pos = wps_add_attrib(pos, SC_Message_Type, &val_B, 1); 

            /* Enrollee Nonce */
            pos = wps_add_attrib(pos, SC_Enrollee_Nonce, wps_data->scEnrolleeInfo.EnrolleeNonce, sizeof(wps_data->scEnrolleeInfo.EnrolleeNonce));  

            /* Registrar Nonce */
            pos = wps_add_attrib(pos, SC_Registrar_Nonce, wps_data->scAPinfo.RegistrarNonce, sizeof(wps_data->scAPinfo.RegistrarNonce));  
            break;

        default:
            wpa_printf(MSG_DEBUG, "%s: received unknown message ID=0x%x", __FUNCTION__, msg_id);
            break;        
    }

    *respDataLen = (u32)pos - (u32)resp_tmp; 
    wpa_printf(MSG_DEBUG, "%s: respDataLen=%d", __FUNCTION__, *respDataLen);

    resp = malloc(*respDataLen);
    if (resp == NULL)
        return NULL;

    memcpy((u8 *)resp, (u8 *)resp_tmp, *respDataLen);

    resp->length = host_to_be16(*respDataLen);
    wpa_printf(MSG_DEBUG, "%s: successfully.", __FUNCTION__);

    return (u8 *)resp;
}

static int eap_wps_save_profile(struct eap_sm *sm)
{
    struct eap_wps_data *wps_data = (struct eap_wps_data *)sm->eap_method_priv;
    struct wpa_supplicant *wpa_s = (struct wpa_supplicant *)sm->msg_ctx;

    syslog(LOG_INFO, " ===> WPS: Writing profile... <===\n");
    
    wpa_printf(MSG_DEBUG, "%s: writing config file - %s.", __FUNCTION__, wpa_s->confname);
    wpa_printf(MSG_DEBUG, "SSID=%s (len=%d)", wps_data->scAPinfo.SSID, strlen(wps_data->scAPinfo.SSID));
    wpa_printf(MSG_DEBUG, "Authentication_Type=%x %x", wps_data->scAPinfo.Authentication_Type[0], wps_data->scAPinfo.Authentication_Type[1]);
    wpa_printf(MSG_DEBUG, "Encryption_Type=%x %x", wps_data->scAPinfo.Encryption_Type[0], wps_data->scAPinfo.Encryption_Type[1]);
    wpa_printf(MSG_DEBUG, "Network_Key=%s (len=%d)", wps_data->scAPinfo.Network_Key, wps_data->scAPinfo.Network_Key_Len);

    /* ssid */
    memset(wpa_s->conf->ssid->ssid, 0, MAX_SSID_LEN+1);
    strcpy(wpa_s->conf->ssid->ssid, wps_data->scAPinfo.SSID);
    wpa_s->conf->ssid->ssid_len = strlen(wps_data->scAPinfo.SSID);
    wpa_printf(MSG_DEBUG, "SSID done.");
    
    /* key_mgmt
     * 0x01 Open, 0x02 WPAPSK, 0x04 Shared, 0x08 WPA, 0x10 WPA2, 0x20 WPA2PSK
     */
    switch (wps_data->scAPinfo.Authentication_Type[1])
    {
        case 0x01:  /* Open */
            wpa_s->conf->ssid->key_mgmt = WPA_KEY_MGMT_NONE;
            break;

        case 0x02:  /* WPAPSK */
            wpa_s->conf->ssid->key_mgmt = WPA_KEY_MGMT_PSK;
            wpa_s->conf->ssid->proto = WPA_PROTO_WPA;
            break;

        case 0x04:  /* Shared */
            wpa_s->conf->ssid->key_mgmt = WPA_KEY_MGMT_WPA_NONE;
            wpa_s->conf->ssid->proto = WPA_PROTO_WPA;
            break;

        case 0x08:  /* WPA */
            wpa_s->conf->ssid->key_mgmt = WPA_KEY_MGMT_IEEE8021X;
            wpa_s->conf->ssid->proto = WPA_PROTO_WPA;
            break;

        case 0x10: /* WPA2 */
            wpa_s->conf->ssid->key_mgmt = WPA_KEY_MGMT_IEEE8021X;
            wpa_s->conf->ssid->proto = WPA_PROTO_RSN; 
            break;
            
        case 0x20:  /* WPA2PSK */
            wpa_s->conf->ssid->key_mgmt = WPA_KEY_MGMT_PSK;
            wpa_s->conf->ssid->proto = WPA_PROTO_RSN; 
            break;
    }
    wpa_printf(MSG_DEBUG, "proto=0x%x and key_mgmt=0x%x done.", 
        wpa_s->conf->ssid->proto, wpa_s->conf->ssid->key_mgmt);

    /* pairwise
     * 0x01 None, 0x02 WEP, 0x04 TKIP, 0x08 AES
     */
    switch (wps_data->scAPinfo.Encryption_Type[1])
    {   
        case 0x01: /* None */
            wpa_s->conf->ssid->pairwise_cipher = WPA_CIPHER_NONE;
            break;
            
        case 0x02: /* WEP */
            wpa_s->conf->ssid->pairwise_cipher = WPA_CIPHER_WEP40 | WPA_CIPHER_WEP104;
            break;
            
        case 0x04: /* TKIP */
            wpa_s->conf->ssid->pairwise_cipher = WPA_CIPHER_TKIP;
            break;

        case 0x08:  /* AES */
            wpa_s->conf->ssid->pairwise_cipher = WPA_CIPHER_CCMP;
            break;
    }
    wpa_printf(MSG_DEBUG, "pairwise cipher=0x%x done.", wpa_s->conf->ssid->pairwise_cipher);

    /* PSK HEX value
     */
    if (wps_data->scAPinfo.Network_Key_Len < 64)
    {
        wpa_printf(MSG_DEBUG, "ssid->passphrase=%s", wpa_s->conf->ssid->passphrase);
        if (wpa_s->conf->ssid->passphrase == 0)
            wpa_s->conf->ssid->passphrase = malloc(64+1);
        memset(wpa_s->conf->ssid->passphrase, 0, 64+1);
        memcpy(wpa_s->conf->ssid->passphrase, wps_data->scAPinfo.Network_Key, wps_data->scAPinfo.Network_Key_Len);
        wpa_printf(MSG_DEBUG, "strlen(ssid->passphrase)=%d", strlen(wpa_s->conf->ssid->passphrase));
        wpa_config_update_psk(wpa_s->conf->ssid);
    }
    else
    {
        memset(wpa_s->conf->ssid->psk, 0, PMK_LEN);
        hexstr2bin(wps_data->scAPinfo.Network_Key, wpa_s->conf->ssid->psk, PMK_LEN);
        wpa_s->conf->ssid->psk_set = 1;
    }
    wpa_printf(MSG_DEBUG, "passphrase done.");

    *(u8 *)(wpa_s->conf->ssid->eap_methods) = EAP_TYPE_NONE;
    wpa_s->conf->ssid->identity[0]=0;
    wpa_s->conf->ssid->identity_len=0;
    
    if (wpa_config_write(wpa_s->confname, wpa_s->conf) < 0)
    {
        wpa_printf(MSG_DEBUG, "%s: writing config error!", __FUNCTION__);
        return -1;
    }
    wpa_printf(MSG_DEBUG, "Writing config file completed.");

    return 0;
}

static void eap_wps_done(struct eap_sm *sm)
{
    struct wpa_supplicant *wpa_s = (struct wpa_supplicant *)sm->msg_ctx;
    
    if (eap_wps_save_profile(sm) < 0)
    {
        wpa_printf(MSG_DEBUG, " ===> WPS: writing profile failed! <===");
        syslog(LOG_INFO, " ===> WPS: writing profile failed! <===\n");
    }
    else
    {
        wpa_sm_cancel_auth_timeout(wpa_s->wpa);

        wpa_printf(MSG_DEBUG, " ===> WPS: complete! <===");
        syslog(LOG_INFO, " ===> WPS: complete! <===\n");
        pbc_done = 1;

        if (wpa_s->conf->ssid->key_mgmt == WPA_KEY_MGMT_PSK)
        {
            if (wpa_drv_set_wpa(wpa_s, 1) < 0)
                wpa_printf(MSG_DEBUG, "Failed to enable WPA in driver.\n");
        }

        wpa_printf(MSG_DEBUG, " Dis-associating AP... and re-connecting...");
        wpa_driver_marvell_mlme(wpa_s->drv_priv, wpa_s->own_addr, IW_MLME_LINK_LOSS, 1);
    }
}

static u8 *eap_wps_process_message(struct eap_sm *sm, u8 *msg, size_t msg_len, size_t *resp_msg_len)
{
    struct eap_wps_data *wps_data = (struct eap_wps_data *)sm->eap_method_priv;
    struct eap_hdr *eap;
    u8 *resp=NULL;

    wpa_printf(MSG_DEBUG,"%s: received EAP packet, size=%d", __FUNCTION__, msg_len);

    eap = (struct eap_hdr *) msg;

    wpa_printf(MSG_DEBUG, "code=%d, identifier=%d, length=%d, msg[4]=%d", 
        eap->code, eap->identifier, be_to_host16(eap->length), msg[4]);

    if(msg[4] == EAP_TYPE_WPS) //Message Type = Reserved
    {
        wpa_printf(MSG_DEBUG, "msg[12]=%d, SC_NextRxPacket=%d", msg[12], wps_data->SC_NextRxPacket);
        switch(msg[12]) //Op-Code (SC Spec. 6.10.1)
        {
            case  WPS_START:
                syslog(LOG_INFO, "WPS_START Received\n");
                wpa_printf(MSG_DEBUG, "WPS_START Received.");
                if(wps_data->SC_NextRxPacket == MRV_EAP_M2) //for sercomm AP issue
                    break;                            
                resp = eap_wps_build_message(sm, MRV_EAP_M1, eap->identifier, msg, msg_len, resp_msg_len);
                wps_data->SC_NextRxPacket = MRV_EAP_M2;
                break;
            case  WPS_ACK:  break;
            case  WPS_NACK: break;
            case  WPS_MSG: 
                wpa_printf(MSG_DEBUG, "RxPacket: %s  (%d)", SC_NextRxPacket_str[wps_data->SC_NextRxPacket], wps_data->SC_NextRxPacket);
                switch(wps_data->SC_NextRxPacket)
                {
                    case MRV_EAP_M2:
                        if(STATUS_SUCCESS == eap_wps_parse_eap(sm, WPS_MESSAGE_TYPE_M2, msg, msg_len))
                        {   
                            wpa_printf(MSG_DEBUG, "WPS: M2 Received");
                            syslog(LOG_INFO, "WPS: M2 Received\n");
                            wps_data->SC_M2DReceived = 0; // clear for M2D flag.
                            resp = eap_wps_build_message(sm, MRV_EAP_M3, eap->identifier, msg, msg_len, resp_msg_len);
                            wps_data->SC_NextRxPacket = MRV_EAP_M4;
                        }
                        else if (STATUS_SUCCESS == eap_wps_parse_eap(sm, WPS_MESSAGE_TYPE_M2D, msg, msg_len))
                        {
                            wpa_printf(MSG_DEBUG, "WPS: M2D Received");
                            syslog(LOG_INFO, "WPS: M2D Received\n");
                            wps_data->SC_M2DReceived = 1; // Set the M2D received flag
                            resp = eap_wps_build_message(sm, MRV_EAP_ACK, eap->identifier, msg, msg_len, resp_msg_len);
                            wps_data->SC_NextRxPacket = MRV_EAP_M2;
                        }
                        break;
                    case MRV_EAP_M4:
                        if(STATUS_SUCCESS == eap_wps_parse_eap(sm, WPS_MESSAGE_TYPE_M4, msg, msg_len))
                        {   
                            wpa_printf(MSG_DEBUG, "WPS: M4 Received");
                            syslog(LOG_INFO, "WPS: M4 Received\n");
                            resp = eap_wps_build_message(sm, MRV_EAP_M5, eap->identifier, msg, msg_len, resp_msg_len);
                            wps_data->SC_NextRxPacket = MRV_EAP_M6;
                        }
                        break;
                    case MRV_EAP_M6:
                        if(STATUS_SUCCESS == eap_wps_parse_eap(sm, WPS_MESSAGE_TYPE_M6, msg, msg_len))
                        {
                            wpa_printf(MSG_DEBUG, "WPS: M6 Received");
                            syslog(LOG_INFO, "WPS: M6 Received\n");
                            resp = eap_wps_build_message(sm, MRV_EAP_M7, eap->identifier, msg, msg_len, resp_msg_len);
                            wps_data->SC_NextRxPacket = MRV_EAP_M8;
                        }
                        break;
                    case MRV_EAP_M8:
                        if(STATUS_SUCCESS == eap_wps_parse_eap(sm, WPS_MESSAGE_TYPE_M8, msg, msg_len))
                        {
                            wpa_printf(MSG_DEBUG, "WPS: M8 Received");
                            syslog(LOG_INFO, "WPS: M8 Received\n");
                            resp = eap_wps_build_message(sm, MRV_EAP_Done, eap->identifier, msg, msg_len, resp_msg_len);
                            wps_data->SC_NextRxPacket = MRV_EAP_Fail;
                        }
                        break;
                    default:
                        wpa_printf(MSG_DEBUG,"fall into here %d", wps_data->SC_NextRxPacket);
                }
                break;
        }

        wpa_printf(MSG_DEBUG,"NextRxPacket %s", SC_NextRxPacket_str[wps_data->SC_NextRxPacket]);
    }

    return resp; 
}

static void * eap_wps_init(struct eap_sm *sm)
{
    struct eap_wps_data *data;
    struct wpa_supplicant *wpa_s = (struct wpa_supplicant *)sm->msg_ctx;

    wpa_printf(MSG_DEBUG,"@#*@#*@#*EAP-WPS: Entered eap_wps_init *#@*#@*#@");

    wpa_printf(MSG_DEBUG,"sizeof(struct eap_wps_data)=%d", sizeof(struct eap_wps_data));
    
    data = malloc(sizeof(struct eap_wps_data));
    if (data == NULL)
        return NULL;

    memset(data, 0, sizeof(struct eap_wps_data));

    wpa_printf(MSG_DEBUG, "My own mac addr="MACSTR, MAC2STR(wpa_s->own_addr));
    wpa_printf(MSG_DEBUG, "Dst addr="MACSTR, MAC2STR(wpa_s->bssid));

    memcpy(data->SC_SourceMac, wpa_s->own_addr, 6);
    memcpy(data->SC_DestMac, wpa_s->bssid, 6);
    memset(&data->scAPinfo, 0, sizeof(SC_AP_INFO));
    memset(&data->scEnrolleeInfo, 0, sizeof(SC_ENROLLEE_INFO));

    if ((wpa_s->conf->ssid->pin==0) || 
        ((wpa_s->conf->ssid->pin) && (!memcmp(wpa_s->conf->ssid->pin, PBC_PIN, 8))))
    {
        memcpy(data->scEnrolleeInfo.PIN, PBC_PIN, 8); /* PBC */
    }
    else if (wpa_s->conf->ssid->pin)
    {
        u32 pin;
        pin = strtoul(wpa_s->conf->ssid->pin, NULL, 0);
        wpa_printf(MSG_DEBUG,"*** pin str=%s, pin=%d", wpa_s->conf->ssid->pin, pin);
        if (wps_validate_checksum(pin))
        {
            syslog(LOG_INFO, "Validate PIN OK.\n");
            wpa_printf(MSG_DEBUG, "%s: validate PIN OK.", __FUNCTION__);
            memcpy(data->scEnrolleeInfo.PIN, wpa_s->conf->ssid->pin, 8);
        }
        else
        {
            syslog(LOG_INFO, "%s: invalid PIN (%d)! checksum should be %d\n", 
                __FUNCTION__, pin, wps_compute_checksum(pin/10));
            wpa_printf(MSG_DEBUG, "%s: invalid PIN (%d)! checksum should be %d", 
                __FUNCTION__, pin, wps_compute_checksum(pin/10));
            free(data);
            return NULL;
        }
    }
    wpa_printf(MSG_DEBUG,"%s: PIN=%s", __FUNCTION__, data->scEnrolleeInfo.PIN);
        
    data->scEnrolleeInfo.PINLen = 8;
    data->SC_NextRxPacket=0;

    if (DHSecret == NULL)
    {
        DHSecret = DH_new();
        DHSecret->p = BN_new();
        DHSecret->g = BN_new(); 
    }

    return data;
}


static void eap_wps_deinit(struct eap_sm *sm, void *priv)
{
    struct eap_wps_data *data = (struct eap_wps_data *)priv;
    
    wpa_printf(MSG_DEBUG,"%s: Entered.", __FUNCTION__);

    if (data)
        free(data);
}

const u8 *eap_wps_process_init(struct eap_sm *sm, 
				EapType eap_type, struct eap_method_ret *ret,
				const u8 *reqData, size_t reqDataLen)
{
	const struct eap_hdr *req;
	const u8 *pos;
	size_t left;

	pos = eap_hdr_validate(eap_type, reqData, reqDataLen, &left);
	if (pos == NULL) {
		ret->ignore = TRUE;
		return NULL;
	}
	req = (const struct eap_hdr *) reqData;

	ret->ignore = FALSE;
	ret->methodState = METHOD_MAY_CONT;
	ret->decision = DECISION_FAIL;
	ret->allowNotifications = TRUE;

	return pos;
}


static u8 *eap_wps_process(struct eap_sm *sm, void *priv,
                            struct eap_method_ret *ret,
                            const u8 *reqData, size_t reqDataLen,
                            size_t *respDataLen)
{
    struct eap_wps_data *data = (struct eap_wps_data *)priv;
    struct eap_hdr *req;

    wpa_printf(MSG_DEBUG, "%s: Received packet (len=%lu) ", __FUNCTION__, (unsigned long) reqDataLen);

    req = (struct eap_hdr *) reqData;
    if ((req->code ==EAP_CODE_FAILURE) && (data->SC_NextRxPacket == MRV_EAP_Fail))
    {
        eap_wps_done(sm);
        ret->ignore = FALSE;
        ret->decision = DECISION_COND_SUCC;    
        ret->methodState = METHOD_DONE;
        return NULL;
    }
    if (eap_wps_process_init(sm, EAP_TYPE_WPS, ret, reqData, reqDataLen) == NULL)
    {
       ret->ignore = TRUE;
    	return NULL;
    }
    if(ntohs(req->length) != reqDataLen)
    {
        wpa_printf(MSG_INFO, "EAP-WPS: Pkt length in pkt(%d) differs from" 
			" supplied (%d)\n", ntohs(req->length), reqDataLen);
        ret->ignore = TRUE;
	    return NULL;
    }

    ret->ignore = FALSE;
    ret->decision = DECISION_COND_SUCC;
    ret->methodState = METHOD_CONT;
    //ret->allowNotifications = FALSE;

    return eap_wps_process_message(sm, (u8 *)reqData, reqDataLen, respDataLen);
}

const struct eap_method eap_method_wps =
{
    .method = EAP_TYPE_WPS ,
    .name = "WPS",
    .init = eap_wps_init,
    .deinit = eap_wps_deinit,
    .process = eap_wps_process,
};


