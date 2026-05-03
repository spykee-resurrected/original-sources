
#include "common.h"

#ifndef EAP_WPS_H
#define EAP_WPS_H

#define PACK_START
#define PACK_END  __attribute__ ((packed))

#define PBC_PIN     "00000000"

struct wps_msg_hdr {
    u8   vendor_id[3];
    u32 vendor_type;
    u8   op_code;
    u8   flags;
} PACK_END;

typedef struct _SC_ENROLLEE_INFO
{
    u8   Version[1];
    u8   MacAddr[6];
    u8   PIN[32];
    u32 PINLen;
    u8   EnrolleeNonce[0x10];
    u8   PublicKey[0xC0];
    u8   AgreedKey[0xC0];
    u8   AuthKey[32];
    u8   KeyWrapKey[16];
    u8   EMSK[32];
    u8   E_HASH1[32];
    u8   E_HASH2[32];
    u8   E_S1[16];
    u8   E_S2[16];
    u8   UUID_E[16];
    u8   IV[16];
}PACK_END SC_ENROLLEE_INFO, *PSC_ENROLLEE_INFO;

typedef struct _SC_AP_INFO
{
    u8   Version[1];
    u8   EnrolleeNonce[16];
    u8   RegistrarNonce[16];
    u8   UUID_R[16];
    u8   PublicKey[192];
    u8   AutthenticationTypeFlag[2];
    u8   EncryptionTypeTypeFlag[2];
    u8   ConnectionTypeTypeFlag[1];
    u8   ConfigMethods[2];
    u8   Manufacturer[64];
    u8   ModelName[32];
    u8   ModelNumber[32];
    u8   SerialNumber[32];
    u8   PrimaryDeviceType[8];
    u8   DeviceName[32];
    u8   RfBands[1];
    u8   AssociationState[2];
    u8   ConfigurationError[2];
    u8   DevicePasswordID[2];
    u8   OSVersion[4];
    u8   FeatureID[4];
    u8   RequestType[1];
    u8   SecondaryDeviceTypeList[128];
    u8   ApplicationList[512];
    u8   PortableDevice[1];     //bool
    u8   EncryptedSettings[16]; //IV
    u8   VendorExtension[1]; //Unknow   size
    u8   Authenticator[8];
    u8   R_HASH1[32];
    u8   R_HASH2[32];
    u8   R_S1[16];
    u8   R_S2[16];
    u8   IV[16];
    u8   EncryptedData[0x100];
    u8   EncryptedDataLen;
    u8   Key_Wrap_Authenticator[8];
    u8   WrapRawData[0x500];
    u8   Credential[0x500];
    u8   NewPassword[64];
    u8   Network_Index[1];
    u8   SSID[32];
    u8   Authentication_Type[2];
    u8   Encryption_Type[2];
    u8   Network_Key_Index[1];
    u8   Network_Key[64];
    u8   Network_Key_Len;
    u8   MAC_Address[6];
}PACK_END SC_AP_INFO, *PSC_AP_INFO;

typedef enum _SIMPLE_CONFIG_ATTRIBUTE
{
    SC_AP_Channel                       = 0x1001,
    SC_Association_State                = 0x1002,
    SC_Authentication_Type              = 0x1003,
    SC_Authentication_TypeFlags         = 0x1004,
    SC_Authenticator                    = 0x1005,
    SC_Config_Methods                   = 0x1008,
    SC_Configuration_Error              = 0x1009,
    SC_Confirmation_URL4                = 0x100A,
    SC_Confirmation_URL6                = 0x100B,
    SC_Connection_Type                  = 0x100C,
    SC_Connection_TypeFlags             = 0x100D,
    SC_Credential                       = 0x100E,
    SC_Device_Name                      = 0x1011,
    SC_Device_Password_ID               = 0x1012,
    SC_E_Hash1                          = 0x1014,
    SC_E_Hash2                          = 0x1015,
    SC_E_SNonce1                        = 0x1016,
    SC_E_SNonce2                        = 0x1017,
    SC_Encrypted_Settings               = 0x1018,
    SC_Encryption_Type                  = 0X100F,
    SC_Encryption_Type_Flags            = 0x1010,
    SC_Enrollee_Nonce                   = 0x101A,
    SC_Feature_ID                       = 0x101B,
    SC_Identity                         = 0X101C,
    SC_Identity_Proof                   = 0X101D,
    SC_Initialization_Vector            = 0x104B,
    SC_Key_Wrap_Authenticator           = 0X101E,
    SC_Key_Identifier                   = 0X101F,
    SC_MAC_Address                      = 0x1020,
    SC_Manufacturer                     = 0x1021,
    SC_Message_Type                     = 0x1022,
    SC_Model_Name                       = 0x1023,
    SC_Model_Number                     = 0x1024,
    SC_Network_Index                    = 0x1026,
    SC_Network_Key                      = 0x1027,
    SC_Network_Key_Index                = 0x1028,
    SC_New_Device_Name                  = 0x1029,
    SC_New_Password                     = 0x102A,
    SC_OOB_Device_Password              = 0X102C,
    SC_OS_Version                       = 0X102D,
    SC_Power_Level                      = 0X102F,
    SC_PSK_Current                      = 0x1030,
    SC_PSK_Max                          = 0x1031,
    SC_Public_Key                       = 0x1032,
    SC_Radio_Enabled                    = 0x1033,
    SC_Reboot                           = 0x1034,
    SC_Registrar_Current                = 0x1035,
    SC_Registrar_Established            = 0x1036,
    SC_Registrar_List                   = 0x1037,
    SC_Registrar_Max                    = 0x1038,
    SC_Registrar_Nonce                  = 0x1039,
    SC_Request_Type                     = 0x103A,
    SC_Response_Type                    = 0x103B,
    SC_RF_Band                          = 0X103C,
    SC_R_Hash1                          = 0X103D,
    SC_R_Hash2                          = 0X103E,
    SC_R_SNonce1                        = 0X103F,
    SC_R_SNonce2                        = 0x1040,
    SC_Selected_Registrar               = 0x1041,
    SC_Serial_Number                    = 0x1042,
    SC_Simple_Config_State              = 0x1044,
    SC_SSID                             = 0x1045,
    SC_Total_Networks                   = 0x1046,
    SC_UUID_E                           = 0x1047,
    SC_UUID_R                           = 0x1048,
    SC_Vendor_Extension                 = 0x1049,
    SC_Version                          = 0x104A,
    SC_X_509_Certificate_Request        = 0x104B,
    SC_X_509_Certificate                = 0x104C,
    SC_EAP_Identity                     = 0x104D,
    SC_Message_Counter                  = 0x104E,
    SC_Public_Key_Hash                  = 0x104F,
    SC_Rekey_Key                        = 0x1050,
    SC_Key_Lifetime                     = 0x1051,
    SC_Permitted_Config_Methods         = 0x1052,
    SC_SelectedRegistrarConfigMethods   = 0x1053,
    SC_Primary_Device_Type              = 0x1054,
    SC_Secondary_Device_Type_List       = 0x1055,
    SC_Portable_Device                  = 0x1056,
    SC_AP_Setup_Locked                  = 0x1057,
    SC_Application_List                 = 0x1058,
    SC_EAP_Type                         = 0x1059
} SIMPLE_CONFIG_ATTRIBUTE, *PSIMPLE_CONFIG_ATTRIBUTE;

typedef struct _SIMPLE_CONFIG_TLV
{
    u16  AttributeType;
    u16  DataLength;
    u8   DATA[0];
} PACK_END SIMPLE_CONFIG_TLV, *PSIMPLE_CONFIG_TLV;

typedef struct  _PRIMARY_DEVICE_TYPE
{
    u16  categoryId;
    u8   oui[4];
    u16  subCategoryId;
} PACK_END PRIMARY_DEVICE_TYPE;

#define WPS_VENDORID1           0x00
#define WPS_VENDORID2           0x37
#define WPS_VENDORID3           0x2A
#define WPS_VENDORTYPE          0x00000001

//WPS Message types
#define WPS_START 0x01
#define WPS_ACK   0x02
#define WPS_NACK  0x03
#define WPS_MSG   0x04
#define WPS_Done  0x05

// Device password ID
#define WPS_DEVICEPWDID_DEFAULT          0x0000
#define WPS_DEVICEPWDID_USER_SPEC        0x0001
#define WPS_DEVICEPWDID_MACHINE_SPEC     0x0002
#define WPS_DEVICEPWDID_REKEY            0x0003
#define WPS_DEVICEPWDID_PUSH_BTN         0x0004
#define WPS_DEVICEPWDID_REG_SPEC         0x0005

//Device Type categories for primary and secondary device types
#define WPS_DEVICE_TYPE_CAT_COMPUTER        1
#define WPS_DEVICE_TYPE_CAT_INPUT_DEVICE    2
#define WPS_DEVICE_TYPE_CAT_PRINTER         3
#define WPS_DEVICE_TYPE_CAT_CAMERA          4
#define WPS_DEVICE_TYPE_CAT_STORAGE         5
#define WPS_DEVICE_TYPE_CAT_NW_INFRA        6
#define WPS_DEVICE_TYPE_CAT_DISPLAYS        7
#define WPS_DEVICE_TYPE_CAT_MM_DEVICES      8
#define WPS_DEVICE_TYPE_CAT_GAME_DEVICES    9
#define WPS_DEVICE_TYPE_CAT_TELEPHONE       10

//Device Type sub categories for primary and secondary device types
#define WPS_DEVICE_TYPE_SUB_CAT_COMP_PC         1
#define WPS_DEVICE_TYPE_SUB_CAT_COMP_SERVER     2
#define WPS_DEVICE_TYPE_SUB_CAT_COMP_MEDIA_CTR  3
#define WPS_DEVICE_TYPE_SUB_CAT_PRTR_PRINTER    1
#define WPS_DEVICE_TYPE_SUB_CAT_PRTR_SCANNER    2
#define WPS_DEVICE_TYPE_SUB_CAT_CAM_DGTL_STILL  1
#define WPS_DEVICE_TYPE_SUB_CAT_STOR_NAS        1
#define WPS_DEVICE_TYPE_SUB_CAT_NW_AP           1
#define WPS_DEVICE_TYPE_SUB_CAT_NW_ROUTER       2
#define WPS_DEVICE_TYPE_SUB_CAT_NW_SWITCH       3
#define WPS_DEVICE_TYPE_SUB_CAT_DISP_TV         1
#define WPS_DEVICE_TYPE_SUB_CAT_DISP_PIC_FRAME  2
#define WPS_DEVICE_TYPE_SUB_CAT_DISP_PROJECTOR  3
#define WPS_DEVICE_TYPE_SUB_CAT_MM_DAR          1
#define WPS_DEVICE_TYPE_SUB_CAT_MM_PVR          2
#define WPS_DEVICE_TYPE_SUB_CAT_MM_MCX          3
#define WPS_DEVICE_TYPE_SUB_CAT_GAM_XBOX        1
#define WPS_DEVICE_TYPE_SUB_CAT_GAM_XBOX_360    2
#define WPS_DEVICE_TYPE_SUB_CAT_GAM_PS          3
#define WPS_DEVICE_TYPE_SUB_CAT_PHONE_WM        1

// RF Band
#define WPS_RFBAND_24GHZ    0x01
#define WPS_RFBAND_50GHZ    0x02

//Identiry for WPS process
#define MVWPS_WPS_VERSION          0x10 /* version 1.0 */
#define MVWPS_ENROLLEE_UUID        "1234567890123456"
#define MVWPS_WPS_MANUFACTURER     "Marvell"
#define MVWPS_WPS_MODEL_NAME       "W8618"
#define MVWPS_WPS_MODEL_NUMBER     "1234567"
#define MVWPS_WPS_SERIAL_NUMBER    "2233445566"
#define MVWPS_WPS_DEVICE_NAME      "VOIP"

/* Authentication Types */
#define WPS_AUTH_TYPE_OPEN      0x0001
#define WPS_AUTH_TYPE_WPAPSK    0x0002
#define WPS_AUTH_TYPE_SHARED    0x0004
#define WPS_AUTH_TYPE_WPA       0x0008
#define WPS_AUTH_TYPE_WPA2      0x0010
#define WPS_AUTH_TYPE_WPA2PSK   0x0020

/* Encryption Types */
#define WPS_ENC_TYPE_NONE       0x0001
#define WPS_ENC_TYPE_WEP        0x0002
#define WPS_ENC_TYPE_TKIP       0x0004
#define WPS_ENC_TYPE_AES        0x0008


typedef enum _SC_MESSAGE_TYPE
{
    WPS_MESSAGE_TYPE_M1 = 0x04,
    WPS_MESSAGE_TYPE_M2,
    WPS_MESSAGE_TYPE_M2D,
    WPS_MESSAGE_TYPE_M3,
    WPS_MESSAGE_TYPE_M4,
    WPS_MESSAGE_TYPE_M5,
    WPS_MESSAGE_TYPE_M6,
    WPS_MESSAGE_TYPE_M7,
    WPS_MESSAGE_TYPE_M8,  //0x0C
    WPS_MESSAGE_TYPE_ACK,
    WPS_MESSAGE_TYPE_NACK,
    WPS_MESSAGE_TYPE_DONE
} SC_MESSAGE_TYPE,* PSC_MESSAGE_TYPE;

typedef enum _MRV_MESSAGE_TYPE
{
    MRV_EAP_START   = 0x00,
    MRV_EAP_REQUEST_Identity,
    MRV_EAP_RESPONSE_Identity,
    MRV_EAP_M1,
    MRV_EAP_M2,
    MRV_EAP_M2D,
    MRV_EAP_M3,
    MRV_EAP_M4,
    MRV_EAP_M5,
    MRV_EAP_M6,
    MRV_EAP_M7,
    MRV_EAP_M8,
    MRV_EAP_Done,
    MRV_EAP_Fail,
    MRV_EAP_ACK
} MRV_MESSAGE_TYPE,* PMRV_MESSAGE_TYPE;


//
#define EAP_HEADER_SETUP(eap, code, identifier, len, type)  \
    eap->Code = code;                                       \
    eap->Identifier = identifier;                           \
    eap->Length = htons(len);                               \
    eap->Type = type;

#define WPS_MSG_HEADER_SETUP(wps_msg_hdr, msg_type, msg_flag)   \
    wps_msg_hdr->vendor_id[0] = WPS_VENDORID1;                   \
    wps_msg_hdr->vendor_id[1] = WPS_VENDORID2;                   \
    wps_msg_hdr->vendor_id[2] = WPS_VENDORID3;                   \
    wps_msg_hdr->vendor_type = htonl(WPS_VENDORTYPE);            \
    wps_msg_hdr->op_code = msg_type;                             \
    wps_msg_hdr->flags = msg_flag;

#define GET_ATTRIBUTE(ptr, type)                \
{                                               \
    u16 tmp;                     \
    memcpy(&tmp, ptr, sizeof(u16));       \
    type = ntohs(tmp);                      \
}while (0);


#define GET_LENGTH(ptr, len)                \
{                                               \
    u16 tmp;                     \
    memcpy(&tmp, (u8 *)ptr+sizeof(u16) , sizeof(u16));       \
    len = ntohs(tmp);                      \
}while (0);

extern u8 is_wps_configured(struct wpa_ssid *ssid);

#endif /* EAP_WPS_H */

