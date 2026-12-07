// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#pragma once

typedef struct __attribute__((packed)) SpecificProtocol
{
    //实时传输长度
    long timeClock,
    
         realTransportLength,
         //实时吞吐量
         realTransportAmount,
         
         totalTransportLength,
         
         totalTransportAmount,
         
         prospectTransportAmount;

    // u_int sourceAddressNetworkSequence;

    int transportLength,
    
        transportAmount,

        timeout,
        
        timeToLive,
        
        sendBufferSize,
        
        receiveBufferSize;

    bool isBindCore,

         isBindInterface,

         isBindLocalHost,

         isLocalLoop,

         isRandomLength;

    void clear()
    {
        // bzero(this, sizeof(this));

        bzero(this, sizeof(SpecificProtocol));
    }

    void initialization()
    {
        clear();

        timeout = -1;

        timeToLive = 1;
    }

    void print() const
    {
        printf("SpecificProtocol.timeClock               type [%s] size [%ld] content [%ld]\n", "long",  sizeof(timeClock), timeClock);

        printf("SpecificProtocol.realTransportLength     type [%s] size [%ld] content [%ld]\n", "long",  sizeof(realTransportLength), realTransportLength);

        printf("SpecificProtocol.realTransportAmount     type [%s] size [%ld] content [%ld]\n", "long",  sizeof(realTransportAmount), realTransportAmount);

        printf("SpecificProtocol.totalTransportLength    type [%s] size [%ld] content [%ld]\n", "long",  sizeof(totalTransportLength), totalTransportLength);

        printf("SpecificProtocol.totalTransportAmount    type [%s] size [%ld] content [%ld]\n", "long",  sizeof(totalTransportAmount), totalTransportAmount);

        printf("SpecificProtocol.prospectTransportAmount type [%s] size [%ld] content [%ld]\n", "long",  sizeof(prospectTransportAmount), prospectTransportAmount);

        printf("SpecificProtocol.transportLength         type [%s] size [%ld] content [%d]\n", " int",  sizeof(transportLength), transportLength);

        printf("SpecificProtocol.transportAmount         type [%s] size [%ld] content [%d]\n", " int",  sizeof(transportAmount), transportAmount);

        printf("SpecificProtocol.timeout                 type [%s] size [%ld] content [%d]\n", " int",  sizeof(timeout), timeout);

        printf("SpecificProtocol.timeToLive              type [%s] size [%ld] content [%d]\n", " int",  sizeof(timeToLive), timeToLive);

        printf("SpecificProtocol.sendBufferSize          type [%s] size [%ld] content [%d]\n", " int",  sizeof(sendBufferSize), sendBufferSize);

        printf("SpecificProtocol.receiveBufferSize       type [%s] size [%ld] content [%d]\n", " int",  sizeof(receiveBufferSize), receiveBufferSize);

        printf("SpecificProtocol.isBindCore              type [%s] size [%ld] content [%d]\n", "bool", sizeof(isBindCore), isBindCore);

        printf("SpecificProtocol.isBindInterface         type [%s] size [%ld] content [%d]\n", "bool", sizeof(isBindInterface), isBindInterface);

        printf("SpecificProtocol.isBindLocalHost         type [%s] size [%ld] content [%d]\n", "bool", sizeof(isBindLocalHost), isBindLocalHost);

        printf("SpecificProtocol.isLocalLoop             type [%s] size [%ld] content [%d]\n", "bool", sizeof(isLocalLoop), isLocalLoop);

        printf("SpecificProtocol.isRandomLength          type [%s] size [%ld] content [%d]\n", "bool", sizeof(isRandomLength), isRandomLength);

        // printf("SpecificProtocol. type [%s] size [%d]\n", "", sizeof());
    }

    SpecificProtocol()
    {
        initialization();
    }    
}SpecificProtocol;