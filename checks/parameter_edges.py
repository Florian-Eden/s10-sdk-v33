"""Extra service probes executed inside graph.py in the same local isolated namespace."""
def exercise(service, known):
    from rcl_interfaces.srv import (ListParameters, GetParameters, GetParameterTypes,
                                    DescribeParameters, SetParameters, SetParametersAtomically)
    from rcl_interfaces.msg import Parameter, ParameterValue
    def request(typ, name='use_sim_time', value=False):
        return Parameter(name=name, value=ParameterValue(type=typ,bool_value=value))
    out={}
    for method,st in [('describe_parameters',DescribeParameters), ('get_parameters',GetParameters),
                      ('get_parameter_types',GetParameterTypes)]:
        for key, names in [('mixed',[known[1],'not_declared','use_sim_time']), ('duplicate',[known[1],known[1]]),('empty',[])]:
            out[method+'_'+key]=service(method,st,names=names)
    for p in ['', 'qos','use_sim_time','/clock','qos_overrides./parameter_events',
              'qos_overrides./parameter_events.publisher','qos_overrides./parameter_events.publisher.depth']:
        for depth in range(5):
            out['depth_'+p+'_'+str(depth)]=service('list_parameters',ListParameters,depth=depth,prefixes=[p])
    for t in [0,2,3,4,5,6,7,8,9]:
        out['wrong_'+str(t)]=service('set_parameters',SetParameters,parameters=[request(t)])
    bad=request(2)
    missing=request(1,'nonexistent')
    ro=request(2,known[0])
    on, off=request(1,value=True),request(1)
    for key,params in [('empty',[]), ('readonly',[ro]), ('bad_first',[bad,missing]),
                       ('undeclared_first',[missing,bad]), ('readonly_last',[missing,ro]),
                       ('invalid_last',[on,bad]), ('readonly_first',[ro,missing]),('type_before_ro',[bad,ro]),
                       ('unset',[request(0)]), ('many',[on,on,off]), ('unset_then_missing',[request(0),missing]),
                       ('duplicate',[on,off]),('same',[off])]:
        out['atomic_'+key]=service('set_parameters_atomically',SetParametersAtomically,parameters=params)
        out['value_'+key]=service('get_parameters',GetParameters,names=['use_sim_time'])
    return out
