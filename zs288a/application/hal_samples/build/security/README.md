
## setools当前支持两种调用模式 ##

（1）、通过其他python 脚本import setools对外暴露的api。

（2）、使用setools提供的命令行模式。


本文提供命令行模式的指令快捷查询：

## 产生新的密钥对 ##

使用默认命名产生（公钥名：public2048.pem 私钥名：prikey2048）：

    python security_process.py gen_key

生成指定命名：

    python security_process.py gen_key --pubkey YOUR_NAME --prikey YOUR_NAME

## 签名 ##
 
    python security_process.py sign --bin YOUR_FW --key YOUR_PRIVATE_KEY



## 验签 ##

    python security_process.py verify --bin YOUR_FW --key YOUR_PUBLIC_KEY --sign SIGN_FILE


## 转公钥格式（to bin） ##

    python security_process.py trans --file YOUR_PUBLIC_KEY_PEM_FILE
    

## 打印Actions FW bin信息 ##

    python security_process.py info --bin YOUR_FW
    
    ========================[BASIC INFO START]=====================
    MAGIC0: 0x48544341
    MAGIC1: 0x41435448
    LOAD RUN ADDR: 0x100087d9
    HEADER NAME:
    BIN FILE TOTAL SIZE: 147172 Bytes ( 0x23ee4 )
    BIN FILE CHECKSUM: 0
    HEADER CHECKSUM: 0
    HEADER TOTAL SIZE: 512 Bytes [NEW]
    VERSION: 0
    [PTLV OFFSET] 0x240e4
    [PTLV TOTAL SIZE] 784
    [TLV OFFSET] 0x243f8
    [TLV TOTAL SIZE] 65535 Bytes
    ========================[BASIC INFO END]========================

## 格式化FW ##

    python security_process.py format --bin YOUR_FW
    


## 添加tlv ##

    python security_process.py --bin YOUR_FW --file NEW_TLV_FILE --mode MODE --type TYPE

    Mode : tlv or ptlv
    举例： 
    如添加签名到app.bin，且签名tlv类型为IMAGE_TLV_RSA2048_PSS=0x8
    python security_process.py --bin app.bin --file sign.bin --mode tlv --type  0x8


## 打印固件tlv信息 ##

    python security_process.py tlv --bin YOUR_FW --type TLV_TYPE