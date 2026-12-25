#include "utils_hmac.h"
#include "utils_md5.h"
#include "utils_sha1.h"

#define KEY_IOPAD_SIZE 64
#define MD5_DIGEST_SIZE 16
#define SHA1_DIGEST_SIZE 20

const char * base64char = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

void utils_hmac_md5(const char *msg, int msg_len, char *digest, const char *key, int key_len)
{
	unsigned char k_ipad[KEY_IOPAD_SIZE];
    unsigned char k_opad[KEY_IOPAD_SIZE];
    unsigned char out[MD5_DIGEST_SIZE];
    int i;
	iot_md5_context context;

	if((NULL == msg) || (NULL == digest) || (NULL == key)) {
        return;
    }

    if(key_len > KEY_IOPAD_SIZE) {
        return;
    }

    memset(k_ipad, 0, sizeof(k_ipad));
    memset(k_opad, 0, sizeof(k_opad));
    memcpy(k_ipad, key, key_len);
    memcpy(k_opad, key, key_len);

    for (i = 0; i < KEY_IOPAD_SIZE; i++) {
        k_ipad[i] ^= 0x36;
        k_opad[i] ^= 0x5c;
    }

    utils_md5_init(&context);
    utils_md5_starts(&context);
    utils_md5_update(&context, k_ipad, KEY_IOPAD_SIZE);
    utils_md5_update(&context, (unsigned char *) msg, msg_len);
    utils_md5_finish(&context, out);

    utils_md5_init(&context);
    utils_md5_starts(&context);
    utils_md5_update(&context, k_opad, KEY_IOPAD_SIZE);
    utils_md5_update(&context, out, MD5_DIGEST_SIZE);
    utils_md5_finish(&context, out);

    for (i = 0; i < MD5_DIGEST_SIZE; ++i) {
        digest[i * 2] = utils_hb2hex(out[i] >> 4);
        digest[i * 2 + 1] = utils_hb2hex(out[i]);
    }
}

void utils_hmac_sha1(const char *msg, int msg_len, char *digest, const char *key, int key_len)
{
    iot_sha1_context context;
    unsigned char k_ipad[KEY_IOPAD_SIZE];
    unsigned char k_opad[KEY_IOPAD_SIZE];
    unsigned char out[SHA1_DIGEST_SIZE];
    int i;

	if((NULL == msg) || (NULL == digest) || (NULL == key)) {
        return;
    }

    if(key_len > KEY_IOPAD_SIZE) {
        return;
    }

    memset(k_ipad, 0, sizeof(k_ipad));
    memset(k_opad, 0, sizeof(k_opad));
    memcpy(k_ipad, key, key_len);
    memcpy(k_opad, key, key_len);

    for (i = 0; i < KEY_IOPAD_SIZE; i++) {
        k_ipad[i] ^= 0x36;
        k_opad[i] ^= 0x5c;
    }

    utils_sha1_init(&context);
    utils_sha1_starts(&context);
    utils_sha1_update(&context, k_ipad, KEY_IOPAD_SIZE);
    utils_sha1_update(&context, (unsigned char *) msg, msg_len);
    utils_sha1_finish(&context, out);

    utils_sha1_init(&context);
    utils_sha1_starts(&context);
    utils_sha1_update(&context, k_opad, KEY_IOPAD_SIZE);
    utils_sha1_update(&context, out, SHA1_DIGEST_SIZE);
    utils_sha1_finish(&context, out);

    for (i = 0; i < SHA1_DIGEST_SIZE; ++i) {
        digest[i * 2] = utils_hb2hex(out[i] >> 4);
        digest[i * 2 + 1] = utils_hb2hex(out[i]);
    }
}

void utils_hmac_sha1_hex(const char *msg, int msg_len, char *digest, const char *key, int key_len)
{
    iot_sha1_context context;
    unsigned char k_ipad[KEY_IOPAD_SIZE];
    unsigned char k_opad[KEY_IOPAD_SIZE];
    unsigned char out[SHA1_DIGEST_SIZE];
    int i;

	if((NULL == msg) || (NULL == digest) || (NULL == key)) {
        return;
    }

    if(key_len > KEY_IOPAD_SIZE) {
        return;
    }

    memset(k_ipad, 0, sizeof(k_ipad));
    memset(k_opad, 0, sizeof(k_opad));
    memcpy(k_ipad, key, key_len);
    memcpy(k_opad, key, key_len);

    for (i = 0; i < KEY_IOPAD_SIZE; i++) {
        k_ipad[i] ^= 0x36;
        k_opad[i] ^= 0x5c;
    }

    utils_sha1_init(&context);
    utils_sha1_starts(&context);
    utils_sha1_update(&context, k_ipad, KEY_IOPAD_SIZE);
    utils_sha1_update(&context, (unsigned char *) msg, msg_len);
    utils_sha1_finish(&context, out);

    utils_sha1_init(&context);
    utils_sha1_starts(&context);
    utils_sha1_update(&context, k_opad, KEY_IOPAD_SIZE);
    utils_sha1_update(&context, out, SHA1_DIGEST_SIZE);
    utils_sha1_finish(&context, out);

    for (i = 0; i < SHA1_DIGEST_SIZE; ++i) {
        digest[i] = out[i];
    }
}

int base64_decode( const char * base64, unsigned char * bindata )
{
    int i, j;
    unsigned char k;
    unsigned char temp[4];
    for ( i = 0, j = 0; base64[i] != '\0' ; i += 4 )
    {
        memset( temp, 0xFF, sizeof(temp) );
        for ( k = 0 ; k < 64 ; k ++ )
        {
            if ( base64char[k] == base64[i] )
                temp[0]= k;
        }
        for ( k = 0 ; k < 64 ; k ++ )
        {
            if ( base64char[k] == base64[i+1] )
                temp[1]= k;
        }
        for ( k = 0 ; k < 64 ; k ++ )
        {
            if ( base64char[k] == base64[i+2] )
                temp[2]= k;
        }
        for ( k = 0 ; k < 64 ; k ++ )
        {
            if ( base64char[k] == base64[i+3] )
                temp[3]= k;
        }

        bindata[j++] = ((unsigned char)(((unsigned char)(temp[0] << 2))&0xFC)) |
                ((unsigned char)((unsigned char)(temp[1]>>4)&0x03));
        if ( base64[i+2] == '=' )
            break;

        bindata[j++] = ((unsigned char)(((unsigned char)(temp[1] << 4))&0xF0)) |
                ((unsigned char)((unsigned char)(temp[2]>>2)&0x0F));
        if ( base64[i+3] == '=' )
            break;

        bindata[j++] = ((unsigned char)(((unsigned char)(temp[2] << 6))&0xF0)) |
                ((unsigned char)(temp[3]&0x3F));
    }
    return j;
}

char * base64_encode( const unsigned char * bindata, char * base64, int binlength )
{
    int i, j;
    unsigned char current;

    for ( i = 0, j = 0 ; i < binlength ; i += 3 )
    {
        current = (bindata[i] >> 2) ;
        current &= (unsigned char)0x3F;
        base64[j++] = base64char[(int)current];

        current = ( (unsigned char)(bindata[i] << 4 ) ) & ( (unsigned char)0x30 ) ;
        if ( i + 1 >= binlength )
        {
            base64[j++] = base64char[(int)current];
            base64[j++] = '=';
            base64[j++] = '=';
            break;
        }
        current |= ( (unsigned char)(bindata[i+1] >> 4) ) & ( (unsigned char) 0x0F );
        base64[j++] = base64char[(int)current];

        current = ( (unsigned char)(bindata[i+1] << 2) ) & ( (unsigned char)0x3C ) ;
        if ( i + 2 >= binlength )
        {
            base64[j++] = base64char[(int)current];
            base64[j++] = '=';
            break;
        }
        current |= ( (unsigned char)(bindata[i+2] >> 6) ) & ( (unsigned char) 0x03 );
        base64[j++] = base64char[(int)current];

        current = ( (unsigned char)bindata[i+2] ) & ( (unsigned char)0x3F ) ;
        base64[j++] = base64char[(int)current];
    }
    base64[j] = '\0';
    return base64;
}
