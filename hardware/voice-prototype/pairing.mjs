import {createHash} from 'node:crypto';
import QRCode from 'qrcode';
import {Bonjour} from 'bonjour-service';
export const bridgeId=(token,port)=>createHash('sha256').update(`${token}:${port}`).digest('hex').slice(0,16);
export function parseConnectionCode(code){
 if(typeof code!=='string'||code.length>1024||!/^[\w-]+$/.test(code))throw Error('Invalid connection code');
 const c=JSON.parse(Buffer.from(code,'base64url').toString('utf8'));
 if(c.v!==1||typeof c.host!=='string'||!/^[A-Za-z0-9][A-Za-z0-9.-]{0,119}$/.test(c.host)||!Number.isInteger(c.port)||c.port<1||c.port>65535||typeof c.token!=='string'||!/^[A-Za-z0-9_-]{16,96}$/.test(c.token)||!/^[a-f0-9]{16}$/.test(c.id)||c.id!==bridgeId(c.token,c.port))throw Error('Invalid connection details');
 return {v:c.v,host:c.host,port:c.port,token:c.token,id:c.id};
}
export async function createPairing({token,port,host}){
 const config={v:1,host,port,token,id:bridgeId(token,port)};
 const code=Buffer.from(JSON.stringify(config)).toString('base64url');parseConnectionCode(code);
 const setupUrl=`http://192.168.4.1/#remi=${code}`;
 const remoteUrl=`http://${host}:${port}/?token=${encodeURIComponent(token)}`;
 const qr=text=>QRCode.toString(text,{type:'svg',errorCorrectionLevel:'M',margin:4,width:280});
 const [setupQr,remoteQr]=await Promise.all([qr(setupUrl),qr(remoteUrl)]);
 return {code,setupUrl,remoteUrl,setupQr,remoteQr};
}
export function serviceOptions({token,port}){
 const id=bridgeId(token,port);return {name:`Remi bridge ${id.slice(0,6)}`,type:'remivoice',protocol:'tcp',port,disableIPv6:true,txt:{id,app:'remi',v:'1'}};
}
export function advertiseBridge({token,port,onError=()=>{}}){
 const bonjour=new Bonjour({},()=>onError('Local discovery is unavailable; QR pairing still has a direct address.'));
 const service=bonjour.publish(serviceOptions({token,port}));service.on('error',()=>onError('Could not advertise the Remi bridge.'));
 return {stop(){bonjour.unpublishAll(()=>bonjour.destroy());}};
}
