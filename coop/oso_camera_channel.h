#ifndef OSO_CAMERA_CHANNEL_H
#define OSO_CAMERA_CHANNEL_H

/* A camera can still request an animation channel after the target lost
 * its animation hierarchy. Use the actor transform until the channel is
 * present again. Leave the script's channel selection and target intact. */
static HIE_tdstSuperObject *oso_camera_channel(HIE_tdstSuperObject *actor,
                                               unsigned char channel)
{
    MS_tdxHandleTo3dData data;
    HIE_tdstSuperObject *part;
    if (!actor || !HIE_fn_hGetSuperObjectObject(actor) ||
        !(data = M_GetMSHandle(actor, 3dData)) || !data->hArrayOfChannels ||
        channel >= fn_ul3dDataGetNumberOfChannels(data)) return actor;
    part = data->hArrayOfChannels[channel].hSupObject;
    return part && part->hGlobalMatrix ? part : actor;
}
#endif
