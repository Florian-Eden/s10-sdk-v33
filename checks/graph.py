"""Inspect a local node and its public ROS services in isolated loopback namespaces."""
import hashlib
import json
import os
from pathlib import Path
import signal
import socket
import pty
import subprocess
import sys
import time

if (socket.if_nameindex()!=[(1,'lo')] or os.readlink('/proc/self/ns/net')==os.environ['HOST_NET_NS']):
    raise SystemExit('use isolate.sh')
import rclpy
from rcl_interfaces.srv import (ListParameters, DescribeParameters, GetParameters,
                                 GetParameterTypes, SetParameters, SetParametersAtomically)
from rcl_interfaces.msg import Parameter, ParameterValue, ParameterType, ParameterEvent
from rosidl_runtime_py.convert import message_to_ordereddict
from rclpy.qos import qos_profile_parameter_events, QoSProfile, DurabilityPolicy
from drdds.msg import JointsData, JointsDataCmd, ImuData
from rosgraph_msgs.msg import Clock

out=Path(sys.argv[1]).resolve()
out.parent.mkdir(parents=True,exist_ok=True)
binary=Path('install/lib/s10_sdk_deploy/rl_deploy')
if len(sys.argv)>2: binary=Path(sys.argv[2])
rclpy.init()
peer=rclpy.create_node('s10_node_check')
node_ns='/rl_deploy'
def event_record(evt):
    if evt.node!=node_ns:return
    e=message_to_ordereddict(evt)
    stamp=e.pop('stamp')
    if stamp['sec']==117 and stamp['nanosec']==410:
        res['stamp_from_clock']=True
    events.append(e)
events=[]
listener=peer.create_subscription(ParameterEvent,'/parameter_events',event_record,qos_profile_parameter_events)
def spin(seconds):
    deadline=time.monotonic()+seconds
    while time.monotonic()<deadline: rclpy.spin_once(peer,timeout_sec=.015)
def service(name,typ,**kwargs):
    client=peer.create_client(typ,node_ns+'/'+name)
    try:
        if not client.wait_for_service(timeout_sec=1.5): raise ValueError('missing service '+name)
        future=client.call_async(typ.Request(**kwargs))
        rclpy.spin_until_future_complete(peer,future,timeout_sec=1.5)
        if not future.done(): raise ValueError('unresponsive service '+name)
        return message_to_ordereddict(future.result())
    finally: peer.destroy_client(client)
def endpoints():
    data={}
    for t,_ in peer.get_topic_names_and_types():
        for category,fn in [('pub',peer.get_publishers_info_by_topic),('sub',peer.get_subscriptions_info_by_topic)]:
            for ep in fn(t):
                if ep.node_name!='rl_deploy':continue
                q=ep.qos_profile
                data[category+':'+t]=dict(topic_type=ep.topic_type,durability=q.durability.name,
                   reliability=q.reliability.name,liveliness=q.liveliness.name,history=q.history.name,
                   depth=q.depth,deadline=q.deadline.nanoseconds,lifespan=q.lifespan.nanoseconds)
    return data
def param(name,value):
    if type(value)==bool:
        v=ParameterValue(type=ParameterType.PARAMETER_BOOL,bool_value=value)
    elif type(value)==int:
        v=ParameterValue(type=ParameterType.PARAMETER_INTEGER,integer_value=value)
    else:
        v=ParameterValue(type=ParameterType.PARAMETER_STRING,string_value=value)
    return Parameter(name=name,value=v)
res={'exe':hashlib.sha256(binary.read_bytes()).hexdigest()}
log=out.with_suffix('.node.log').open('wb')
joints=peer.create_publisher(JointsData,'/JOINTS_DATA',10)
imu=peer.create_publisher(ImuData,'/IMU_DATA',10)
clock=peer.create_publisher(Clock,'/clock',10)
def feedback():
    msg=JointsData()
    offset=(time.monotonic()%1)*.005
    for j in msg.data.joints_data:
        j.position=offset
        j.status_word=1
    joints.publish(msg)
    imu.publish(ImuData())
    stamp=Clock()
    stamp.clock.sec, stamp.clock.nanosec=117,410
    clock.publish(stamp)
timer=peer.create_timer(.01,feedback)
master,slave=pty.openpty()
child=subprocess.Popen(['stdbuf','-oL',binary],stdin=slave,stdout=log,stderr=subprocess.STDOUT)
try:
    os.close(slave)
    spin(2.0)
    assert child.poll() is None,child.returncode
    res['graph']=endpoints()
    services=sorted(peer.get_service_names_and_types_by_node('rl_deploy','/'))
    res['services']=services
    print('endpoints',sorted(res['graph']),'services',len(services),flush=True)
    if services:
        events.clear()
        names=service('list_parameters',ListParameters)['result']['names']
        res['names']=names
        print('names',names,flush=True)
        for method,stype in [('describe_parameters',DescribeParameters),('get_parameters',GetParameters),
                             ('get_parameter_types',GetParameterTypes)]:
            res[method]=service(method,stype,names=names)
            res[method+'_unknown']=service(method,stype,names=['no_such_parameter'])
        res['list_depth']=service('list_parameters',ListParameters,depth=1)
        res['list_prefix']=service('list_parameters',ListParameters,prefixes=['qos_overrides'])
        for k,name,v in [('absent','no_such_parameter',False),('bad_type','use_sim_time',3),
                         ('readonly',names[0],42),('sim_on','use_sim_time',True)]:
            res[k]=service('set_parameters',SetParameters,parameters=[param(name,v)])
        spin(.25)
        res['sim_graph']=endpoints()
        full=service('list_parameters',ListParameters)['result']
        res['full_list']=full
        for method,stype in [('describe_parameters',DescribeParameters),('get_parameters',GetParameters),
                             ('get_parameter_types',GetParameterTypes)]:
            res['sim_'+method]=service(method,stype,names=full['names'])
        for n in range(1,5):
            res['prefix_depth_'+str(n)]=service('list_parameters',ListParameters,depth=n,prefixes=['qos_overrides'])
        res['sim_value']=service('get_parameters',GetParameters,names=['use_sim_time'])
        res['atomic_bad']=service('set_parameters_atomically',SetParametersAtomically,parameters=[param('use_sim_time',False),param('not_declared',0)])
        res['before_clear']=service('get_parameters',GetParameters,names=['use_sim_time'])
        res['atomic_clear']=service('set_parameters_atomically',SetParametersAtomically,parameters=[param('use_sim_time',False)])
        spin(.25)
        res['after_graph']=endpoints()
        res['after_clear']=service('get_parameters',GetParameters,names=['use_sim_time'])
        res['list_after_clear']=service('list_parameters',ListParameters)
        res['repeat']=service('set_parameters',SetParameters,parameters=[param('use_sim_time',True),param('use_sim_time',1)])
        spin(.2)
        res['repeat_clear']=service('set_parameters',SetParameters,parameters=[param('use_sim_time',False)])
        spin(.2)
        res['events']=events
        if os.environ.get('S10_PARAMETER_EDGES'):
            from parameter_edges import exercise
            res['edge_cases']=exercise(service,names)
            spin(.3)
    # Deliberate mismatches in both directions in the isolated namespace.
    from rclpy.qos import ReliabilityPolicy
    mismatch=peer.create_publisher(JointsData,'/JOINTS_DATA',QoSProfile(depth=1,reliability=ReliabilityPolicy.BEST_EFFORT))
    mismatch2=peer.create_subscription(JointsDataCmd,'/JOINTS_CMD',lambda _:None,
        QoSProfile(depth=1,durability=DurabilityPolicy.TRANSIENT_LOCAL))
    spin(.35)
    assert child.poll() is None
finally:
    if child.poll() is None:
        child.send_signal(signal.SIGINT)
        try: child.wait(timeout=4)
        except subprocess.TimeoutExpired:child.terminate()
        try: child.wait(timeout=.2)
        except subprocess.TimeoutExpired:child.kill(); child.wait()
    log.close()
    os.close(master)
    res['exit']=child.returncode
    lines=out.with_suffix('.node.log').read_text(errors='replace').splitlines()
    res['event_warning']=sorted(l.split(']: ')[-1] for l in lines if 'incompatible QoS' in l)
    res['joints']=sum(' data updated at ' in l for l in lines)
    out.write_text(json.dumps(res,indent=2,sort_keys=True)+'\n')
    print('QoS warning',res['event_warning'])
    peer.destroy_node()
    rclpy.shutdown()
