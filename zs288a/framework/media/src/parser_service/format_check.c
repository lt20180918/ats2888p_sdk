
#include <stdio.h>
#include <string.h>
#include <arithmetic.h>

typedef struct{
	char *data_buf_addr;
	int data_buf_len;
	int file_hdr_len;
	int sub_format;
	storage_io_t *storage_io;
}m_info_t;

static int32_t read_n_bytes(m_info_t *music_info, int32_t count, uint8_t *header)
{
    int32_t ret = count;
    int32_t i, bytes_read;
    uint8_t *bs_ptr, *hdr_ptr;
    storage_io_t *storage_io = music_info->storage_io;

    bs_ptr = (uint8_t *) music_info->data_buf_addr + 512 - music_info->data_buf_len;
    hdr_ptr = header;
    i = 0;
    while (i < count)
    {
        if (music_info->data_buf_len > 0)
        {
            hdr_ptr[i] = bs_ptr[i];
            i++;
            music_info->data_buf_len--;
        }
        else
        {
            bytes_read = storage_io->read(music_info->data_buf_addr, 1, 512, storage_io);
            if (bytes_read <= 0)
            {
                ret = -1;
                goto read_n_bytes_exit_0;
            }
            music_info->data_buf_len += bytes_read;
            bs_ptr = (uint8_t *) music_info->data_buf_addr - i;
        }
    }
    read_n_bytes_exit_0: return ret;
}

static int32_t skip_n_bytes(m_info_t *music_info, int32_t count)
{
    int32_t ret = 0;
    int32_t bytes_read, page_skip;
    storage_io_t *storage_io = music_info->storage_io;

    if (music_info->data_buf_len > count)
    {
        music_info->data_buf_len -= count;
    }
    else
    {
        page_skip = (int32_t) ((uint32_t) (count - music_info->data_buf_len) & 0xfffffe00);
        if (page_skip != 0)
        {
            storage_io->seek(storage_io, page_skip, STORAGEIO_SEEK_CUR);
        }
        bytes_read = storage_io->read(music_info->data_buf_addr, 1, 512, storage_io);
        if (bytes_read <= 0)
        {
            ret = -1;
            goto skip_n_bytes_exit_0;
        }
        music_info->data_buf_len = bytes_read - ((count - music_info->data_buf_len) & 0X1FF);
    }
    skip_n_bytes_exit_0: return ret;
}

static int32_t set_n_bytes(m_info_t *music_info, int32_t count)
{
    int32_t ret = 0;
    int32_t bytes_read;
    storage_io_t *storage_io = music_info->storage_io;

    storage_io->seek(storage_io, (int32_t) ((uint32_t) count & 0xfffffe00), STORAGEIO_SEEK_SET);
    bytes_read = storage_io->read(music_info->data_buf_addr, 1, 512, storage_io);
    if (bytes_read <= 0)
    {
        ret = -1;
        goto set_n_bytes_exit_0;
    }
    music_info->data_buf_len = bytes_read - (count & 0X1FF);

    set_n_bytes_exit_0: return ret;
}

static int32_t adts_aac_check(m_info_t *music_info)
{
    int32_t ret = 0;
    int32_t getbytes = 0; //, readlen = 0;
    uint8_t *header;
    int32_t sf_index;
    int32_t frame_length;
    //int32_t frame_index;
    //int32_t frame_length_10;

    set_n_bytes(music_info, music_info->file_hdr_len);
    header = (uint8_t *) music_info->data_buf_addr + 512;

    getbytes = read_n_bytes(music_info, 10, header);

    if ((header[2] & 0xC0) != 0x40)
    {
        //profile is not 01 Low Complexity(LC)--- AAC LC
        ret = -1;
        goto adts_aac_check_exit;
    }

    sf_index = (header[2] & 0x3C) >> 2;
    if ((sf_index <= 2) || (sf_index >= 12))
    {
        // > 48kHz, or reserve
        ret = -1;
        goto adts_aac_check_exit;
    }

    frame_length = (int32_t) (((((uint32_t) header[3] & 0x3)) << 11) | ((uint32_t) header[4] << 3)
            | ((uint32_t) header[5] >> 5));

    skip_n_bytes(music_info, frame_length - 10);

    getbytes = read_n_bytes(music_info, 10, header);

	//支持mpeg 4的aac 码流 2012-10-16 14:21:30
    if ((header[0] == 0xFF) && ((header[1] & 0xF6) == 0xF0))
    {
        //confirm next frame
        ret = 0;
    }
    else
    {
        ret = -1;
    }
    adts_aac_check_exit: return ret;//only support aac lc?
}



enum DCASyncwords {
    DCA_SYNCWORD_CORE_BE        = 0x7FFE8001,
    DCA_SYNCWORD_CORE_LE        = 0xFE7F0180,
    DCA_SYNCWORD_CORE_14B_BE    = 0x1FFFE800,
    DCA_SYNCWORD_CORE_14B_LE    = 0xFF1F00E8,
    DCA_SYNCWORD_XCH            = 0x5A5A5A5A,
    DCA_SYNCWORD_XXCH           = 0x47004A03,
    DCA_SYNCWORD_X96            = 0x1D95F262,
    DCA_SYNCWORD_XBR            = 0x655E315E,
    DCA_SYNCWORD_LBR            = 0x0A801921,
    DCA_SYNCWORD_XLL            = 0x41A29547,
    DCA_SYNCWORD_SUBSTREAM      = 0x64582025,
    DCA_SYNCWORD_SUBSTREAM_CORE = 0x02B09261,
};
#define WAV_OBJ_HDR_LEN (36)
static int32_t wavcheck(m_info_t *music_info)
{
    int32_t ret = 0;
    int32_t getbytes = 0, readlen = 0;
    uint8_t *header;
    int32_t nFormatTag = 0, nChannels, nBitsPerSample, chunk_size;
    int32_t nSamplesPerSec, nAvgBytesPerSec, nBlockAlign, nExtension = 0;
    //int32_t tempval;
	//int32_t *pInt32;
	uint32_t state;
	

    set_n_bytes(music_info, music_info->file_hdr_len);
    header = (uint8_t *) music_info->data_buf_addr + 512;

	skip_n_bytes(music_info, 12);
	readlen = 12;

    do
    {
        getbytes = read_n_bytes(music_info, 8, header);
        readlen += 8;
        if (getbytes < 8)
        {
            ret = -1;
            goto wavcheck_exit_0;
        }
        chunk_size = (int32_t) (((uint32_t) header[7] << 24) | ((uint32_t) header[6] << 16) | ((uint32_t) header[5] << 8)
                | (uint32_t) header[4]);
        if ((header[0] == 0x64) && (header[1] == 0x61) && (header[2] == 0x74) && (header[3] == 0x61))//data
        {
            
            break;
        }
        if(((chunk_size & 0xff000000) != 0))
        {
            /*fix bug: ADPCM_22050kHz.wav播放异常，chunk size太大*/
            ret = -1;
            goto wavcheck_exit_0;
        }        
        
		else if((header[0] == 0x66) && (header[1] == 0x6D) && (header[2] == 0x74) && (header[3] == 0x20))//fmt
		{

			/*fix bug:ADPCM_MS_44100kHz_64kbps.MP3.wav 播放死机，实际blocksize为0x3f9*/
			header[38] = 0;
			header[39] = 0;
			getbytes = read_n_bytes(music_info, chunk_size, header + 20);
			nFormatTag = header[20];
			if(nFormatTag == 0xfe)//0xfffe subfomat = 0x1
			{	//支持wav extension的特殊wav文件
				nFormatTag = header[44];			
			}
			nChannels = header[22];
			nSamplesPerSec = (int32_t) (((uint32_t) header[27] << 24) | ((uint32_t) header[26] << 16) | ((uint32_t) header[25] << 8)
					| (uint32_t) header[24]);
			nAvgBytesPerSec = (int32_t) (((uint32_t) header[31] << 24) | ((uint32_t) header[30] << 16) | ((uint32_t) header[29] << 8)
					| (uint32_t) header[28]);
			nBlockAlign = (int32_t) (((uint32_t) header[33] << 8) | (uint32_t) header[32]);
			nBitsPerSample = header[34];

			nExtension = 0;
			/*WAV_IMA_ADPCM WAV_MS_ADPCM WAV_ALAW WAV_ULAW*/
			if ((nFormatTag == 0x2) || (nFormatTag == 0x11) || (nFormatTag == 0x6) || (nFormatTag == 0x7))
			{
				nExtension = (int32_t) (((uint32_t) header[39] << 8) | (uint32_t) header[38]);
			}
		}
		else
		{
			skip_n_bytes(music_info, chunk_size);
		}
        readlen += chunk_size;
    } while (1);

    music_info->file_hdr_len += readlen;


    getbytes = read_n_bytes(music_info, 6, header);//for dts check
    readlen += 6;
	state = (((uint32_t) header[0] << 24) | ((uint32_t) header[1] << 16) | ((uint32_t) header[2] << 8)
					| (uint32_t) header[3]);

    if(((state == DCA_SYNCWORD_CORE_14B_LE  && (header[4] & 0xF0) == 0xF0 &&  header[5]         == 0x07) || \
     (state == DCA_SYNCWORD_CORE_14B_BE &&  header[4]         == 0x07 && (header[5] & 0xF0) == 0xF0) || \
      state == DCA_SYNCWORD_CORE_LE || state == DCA_SYNCWORD_CORE_BE || state == DCA_SYNCWORD_SUBSTREAM))
	{
		//is_dts_flag = 1;
        ret = -1;
        goto wavcheck_exit_0;//Not support dts stream
	}
	
	 if ((nFormatTag == 0x2) || (nFormatTag == 0x11))
    {
       
        if(nExtension == 0)
        {
            /*fix bug: ADPCM_MS_44100kHz_64kbps.MP3.wav播放死机，现在报错退出*/
            ret = -1;
            goto wavcheck_exit_0;
        }
    }
    music_info->sub_format = nFormatTag;


    wavcheck_exit_0: return ret;
}
static int32_t aaxcheck(m_info_t *music_info)
{
    int32_t ret = 0;
    int32_t getbytes = 0, readlen = 0, skip_bytes = 0;
    uint8_t *header;
    uint32_t tmp;


    set_n_bytes(music_info, music_info->file_hdr_len);
    header = (uint8_t *) music_info->data_buf_addr + 512;

    while (1)
    {
        getbytes = read_n_bytes(music_info, 8, header);
        if (getbytes < 8)
        {
            ret = -1;
            goto aaxcheck_exit_0;
        }
        readlen += 8;
        skip_bytes = (int32_t) (((uint32_t) header[0] << 24) | ((uint32_t) header[1] << 16) | ((uint32_t) header[2] << 8)
                | (uint32_t) header[3]);
        tmp = (((uint32_t) header[4] << 24) | ((uint32_t) header[5] << 16) | ((uint32_t) header[6] << 8)
                | ((uint32_t) header[7]));
				if (0x20202020 == skip_bytes)// 异常码流退出 mdfy by leishen 2015-12-03
				{
					goto aaxcheck_exit_0;
				}
        if (tmp == 0x6d6f6f76)
        {
            skip_bytes = 0;//moov
            goto aaxcheck_loop_0;
        }
        if (tmp == 0x7472616b)
        {
            skip_bytes = 0;//trak
            goto aaxcheck_loop_0;
        }
        if (tmp == 0x6d646961)
        {
            skip_bytes = 0;//mdia
            goto aaxcheck_loop_0;
        }
       if (tmp == 0x6d766864)//mvhd
        {
            getbytes = read_n_bytes(music_info, 32, header);//20
            readlen += 32;
            skip_bytes -= 8 + 32;
            goto aaxcheck_loop_0;
        }
        if (tmp == 0x6d646864)
        {
            getbytes = read_n_bytes(music_info, 24, header);//20
            readlen += 24;
            skip_bytes -= 8 + 24;
            goto aaxcheck_loop_0;
        }
        if (tmp == 0x6d696e66)
        {
            skip_bytes = 0;//minf
            goto aaxcheck_loop_0;
        }
        if (tmp == 0x7374626c)
        {
            skip_bytes = 0;//stbl
            goto aaxcheck_loop_0;
        }
        if (tmp == 0x73747364)
        {
            skip_bytes = 8;//stsd
            goto aaxcheck_loop_0;
        }
        if (tmp == 0x61617664)
        {
            skip_bytes = 28;//aavd
            goto aaxcheck_loop_0;
        }
        if (tmp == 0x65736473)
        {
            getbytes = read_n_bytes(music_info, 32, header);//20
            readlen += 32;
            break;//esds
            //skip_bytes -= 8 + 32;
        }
        /*is mp4a*/
        if (tmp == 0x6d703461)
        {
            
            break;
        }
        /*is alac*/
        if (tmp == 0x616c6163)
        {
            ret = -1;
            goto aaxcheck_exit_0;
        }
        skip_bytes -= 8;
        if(skip_bytes < 0)
        {
        	ret = -1;
        	goto aaxcheck_exit_0;//异常码流 mdat chunk size error  BUG01839929
        } 
        aaxcheck_loop_0:skip_n_bytes(music_info, skip_bytes);
        readlen += skip_bytes;
    }

    aaxcheck_exit_0: return ret;
}

int32_t as_decoder_format_check(void *storage, char *extension, char *share_buf_1k)
{
    storage_io_t *storage_io = (storage_io_t *)storage;
    uint32_t file_len = 0, id3_len = 0;
    int32_t ret = 0;
    int32_t getbytes = 0;
    uint8_t *header;
    int32_t tagsize;
    uint32_t tmp, tmp1;
    m_info_t  music_info;


    
    memset(&music_info,0,sizeof(music_info));
    music_info.storage_io = storage_io;

    storage_io->seek(storage_io, 0, STORAGEIO_SEEK_END);
    file_len = storage_io->tell(storage_io, STORAGEIO_TELL_END);
    storage_io->seek(storage_io, 0, STORAGEIO_SEEK_SET);


   
    /* format check buffer, bitstream buffer 512 bytes and header buffer*/

   music_info.data_buf_addr = (int8_t *) share_buf_1k;//FOMAT_CHECK_SRAME_ADDR;


    music_info.data_buf_len = 0;
    header = (uint8_t *) music_info.data_buf_addr + 512;

    getbytes = read_n_bytes(&music_info, 10, header);
    if (getbytes < 0)
    {
        ret = -1;
        goto format_check_exit_0;
    }
    strcpy(extension,"und");
    /* 跳过多个ID3信息 */
    while (1)
    {
        if (!((header[0] == 0x49) && (header[1] == 0x44) && (header[2] == 0x33)))
        {
            break;
        }
        /* check high bit is not used */
        if (((header[6] | header[7] | header[8] | header[9]) & 0x80) == 0x80)
        {
            /*Bad ID3, skip ID3 */
            break;
        }

        tagsize = (int32_t) (((uint32_t) header[6] << 21) | ((uint32_t) header[7] << 14) | ((uint32_t) header[8] << 7)
                | ((uint32_t) header[9]));

        id3_len += (tagsize + 10);
        if (file_len < id3_len)
        {
            ret = -1;
            goto format_check_exit_0;
        }

		skip_n_bytes(&music_info, id3_len - 10);
        /* get another 10bytes for format decision */
        getbytes = read_n_bytes(&music_info, 10, header);
        if (getbytes < 10)
        {
            ret = -1;
            goto format_check_exit_0;
        }
    }

    music_info.file_hdr_len = id3_len;

    getbytes = read_n_bytes(&music_info, 2, header + 10);//extend to 12 bytes

    tmp = (((uint32_t) header[0] << 24) | ((uint32_t) header[1] << 16) | ((uint32_t) header[2] << 8) | ((uint32_t) header[3]));

    //兼容act工具制作的文件
    tmp1 = (((uint32_t) header[8] << 24) | ((uint32_t) header[9] << 16) | ((uint32_t) header[10] << 8) | ((uint32_t) header[11]));
    if(tmp1 == 0x57415645)
    {
        tmp = 0x52494646;
    }

    switch (tmp)
    {
        //ASF header 0x30,0x26,0xB2,0x75"
        case 0x3026B275:
        if(music_info.file_hdr_len != 0)
        {
        	ret = -1;//special wma include id3, not support
          goto format_check_exit_0;        
        }
        strcpy(extension,"wma");
        break;

        //"RIFF"?" 0x52,0x49,0x46,0x46"
        case 0x52494646:
        ret = wavcheck(&music_info);
        if (ret < 0)
        {
            goto format_check_exit_0;
        }
        if(music_info.sub_format == 0x55)
        {
            /*mp3 in wav container*/
            strcpy(extension,"mp3");
        }
        else
        {
        		strcpy(extension,"wav");
        }
        break;

        //"oggs"?" 0x4f,0x67,0x67,0x53"
        case 0x4f676753:
        	strcpy(extension,"ogg");
        	break;
        //not support AAC ADIF
        case 0x41444946:
					ret = -1;
          goto format_check_exit_0;
					break;

        //APE:"MAC "?" 0x4D,0x41,0x43,0x20"
        case 0x4D414320:
        	strcpy(extension,"ape");
        break;

        //fLaC"?" 0x66,0x4c,0x61,0x43"
        case 0x664c6143:
        	strcpy(extension,"flac");
        break;

        default:

        tmp = (((uint32_t) header[4] << 24) | ((uint32_t) header[5] << 16) | ((uint32_t) header[6] << 8)
                | ((uint32_t) header[7]));
        //ftyp"?" 0x66,0x74,0x79,0x70"
        if (tmp == 0x66747970)
        {
            /*aax "?" 0x61,0x61,0x78,0x20*/
            tmp = (((uint32_t) header[8] << 24) | ((uint32_t) header[9] << 16) | ((uint32_t) header[10] << 8)
                    | ((uint32_t) header[11]));
            /*aax "?" 0x6d,0x70,0x34,0x32*/
            if ((tmp == 0x61617820))
            {
                ret = aaxcheck(&music_info);
                if (ret != 0)
                {
                    goto format_check_exit_0;
                }
                strcpy(extension,"aax");
            }
            /*mp42"?" 0x6d,0x70,0x34,0x32 ; 3gp6 "?" 0x33,0x67,0x70,0x36 ; isom "?" 0x69 0x73 0x6f 0x6d; M4A "?" 0x4d,0x34,0x41,0x20*/
            else //if ((tmp == 0x6d703432) || (tmp == 0x33677036) || (tmp == 0x69736f6d) || (tmp == 0x4d344120))
            {
                ret = aaxcheck(&music_info);//不支持alac
                if (ret != 0)
                {
                    ret = -1;
                    goto format_check_exit_0;
                }
                strcpy(extension,"aac");
            }
            //else
            //{
            //    ret = -1;
            //    goto format_check_exit_0;
            //}
        }
        else if (tmp == 0x57907536)//aa flag
        {    strcpy(extension,"aud");
        }
        else
        {
        	  if(header[0] == 0x47 && !(header[0+1] & 0x80) && (header[0+3] & 0x30))
						{
								getbytes = read_n_bytes(&music_info, 196, header + 12);//extend to 208 bytes
								if (getbytes < 0)
								{
					 					ret = -1;
										goto format_check_exit_0;
								}

								if(header[188]==0x47 ||  header[192]==0x47 || header[204]==0x47)
								{
										strcpy(extension,"aac");
										break;
								}

				
						}
            //adts_aac_check, only support AAC LC
            //支持mpeg 4的aac 码流 2012-10-16 14:21:30
            if((header[0] == 0xFF) && ((header[1] & 0xF6) == 0xF0))
            {
                //adts_aac_synword and ID layer match, layer match means it is not mp3 frame header
                ret = adts_aac_check(&music_info);
                if(ret == 0)
                {
                	  strcpy(extension,"aac");
                    break;
                }
            }
            strcpy(extension,"mp3");
        }

        break;
    }
    storage_io->seek(storage_io, 0, STORAGEIO_SEEK_SET);
    format_check_exit_0: return ret;
}
