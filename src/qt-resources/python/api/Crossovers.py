# Copyright (C) 2014 The University of Sydney, Australia
# 
# This file is part of GPlates.
# 
# GPlates is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License, version 2, as published by
# the Free Software Foundation.
# 
# GPlates is distributed in the hope that it will be useful, but WITHOUT
# ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
# FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
# for more details.
# 
# You should have received a copy of the GNU General Public License along
# with this program; if not, write to Free Software Foundation, Inc.,
# 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.


# Aliased with a leading underscore so they do not become public attributes of the
# 'pygplates' module (this file is exec'd into the module namespace).
from collections import namedtuple as _namedtuple
from functools import partial as _partial



# The maximum number of iterations over all crossovers to be synchronised.
# If this is exceeded then it's likely there was an infinite cycle.
_MAX_CROSSOVER_ITERATIONS = 8


# An enumeration (class with static integers) to determine how to synchronise a crossover.
class CrossoverType(object):
    """How a crossover is synchronised: which of its two rotation sequences is changed to match the other.

    A value is found in the *type* of a :class:`Crossover`, and is accepted (or returned) by the *crossover_type_function*
    argument of :func:`find_crossovers` and :func:`synchronise_crossovers`. The values are integers.

    ============================================== ==============
    Value                                          Description
    ============================================== ==============
    CrossoverType.unknown                          The type is not known. The crossover cannot be synchronised, and :func:`synchronise_crossovers`
                                                   reports it as an error.
    CrossoverType.ignore                           The crossover is left as it is.
    CrossoverType.synch_old_crossover_and_stages   Every finite rotation in the *old* crossover sequence is changed, such that the old sequence
                                                   matches the young sequence at the crossover time and keeps its *stage* rotations. The young
                                                   crossover sequence is not changed.
    CrossoverType.synch_old_crossover_only         Only the finite rotation at the crossover time in the *old* crossover sequence is changed. The
                                                   older finite rotations of that sequence, and the young crossover sequence, are not changed.
    CrossoverType.synch_young_crossover_and_stages Every finite rotation in the *young* crossover sequence is changed, such that the young sequence
                                                   matches the old sequence at the crossover time and keeps its *stage* rotations. The old crossover
                                                   sequence is not changed. This can result in a non-zero finite rotation at present day if the young
                                                   sequence includes present day.
    CrossoverType.synch_young_crossover_only       Only the finite rotation at the crossover time in the *young* crossover sequence is changed. The
                                                   younger finite rotations of that sequence, and the old crossover sequence, are not changed.
    ============================================== ==============

    .. seealso:: :ref:`pygplates_primer_crossover_types` in the *Primer* documentation.
    """
    unknown = 0
    synch_old_crossover_and_stages = 1
    synch_old_crossover_only = 2
    synch_young_crossover_and_stages = 3
    synch_young_crossover_only = 4
    ignore = 5
    
    # Private static method.
    @staticmethod
    def _is_valid(type):
        """Returns True if 'type' is a valid enumeration."""
        return (isinstance(type, int) and
            type >= CrossoverType.unknown and
            type <= CrossoverType.ignore)
    
    # Private static method.
    @staticmethod
    def _synch_young_crossover(type):
        """Returns True if 'type' specifies that the young crossover should be synchronised."""
        return (type == CrossoverType.synch_young_crossover_and_stages or
            type == CrossoverType.synch_young_crossover_only)
    
    # Private static method.
    @staticmethod
    def _synch_old_crossover(type):
        """Returns True if 'type' specifies that the old crossover should be synchronised."""
        return (type == CrossoverType.synch_old_crossover_and_stages or
            type == CrossoverType.synch_old_crossover_only)
    
    # Private static method.
    @staticmethod
    def _synch_stages(type):
        """Returns True if 'type' specifies that the stages in the crossover sequence should be synchronised."""
        return (type == CrossoverType.synch_old_crossover_and_stages or
            type == CrossoverType.synch_young_crossover_and_stages)


# A (class) namespace for some common functions to determine crossover type.
class CrossoverTypeFunction(object):
    """Functions that determine the :class:`type<CrossoverType>` of a crossover from a tag in a rotation file comment.

    Each is a static method that can be passed as the *crossover_type_function* argument of :func:`find_crossovers`
    and :func:`synchronise_crossovers`. Each looks for one of the following tags in the description (the comment
    in a rotation file) of the *young* crossover pole, which is the last time sample in the young crossover sequence:

    =========== ==============
    Tag         Crossover type
    =========== ==============
    ``@xo_ig``  ``CrossoverType.ignore``
    ``@xo_ys``  ``CrossoverType.synch_old_crossover_and_stages``
    ``@xo_yf``  ``CrossoverType.synch_old_crossover_only``
    ``@xo_os``  ``CrossoverType.synch_young_crossover_and_stages``
    ``@xo_of``  ``CrossoverType.synch_young_crossover_only``
    =========== ==============

    The functions differ only in the type they return when no tag is found.

    You can also write your own function. It accepts the same six arguments and returns a :class:`CrossoverType` value.

    .. seealso:: :ref:`pygplates_primer_crossover_types` in the *Primer* documentation.
    """

    @staticmethod
    def type_from_xo_tags_in_comment(
            crossover_time,
            moving_plate_id,
            young_crossover_fixed_plate_id,
            old_crossover_fixed_plate_id,
            young_crossover_rotation_sequence,
            old_crossover_rotation_sequence):
        """type_from_xo_tags_in_comment(crossover_time, moving_plate_id, young_crossover_fixed_plate_id, old_crossover_fixed_plate_id, young_crossover_rotation_sequence, old_crossover_rotation_sequence)
        Return the crossover type of the tag in the description of the young crossover pole, or ``CrossoverType.unknown`` if there is no tag.

        :param crossover_time: the crossover time
        :type crossover_time: float
        :param moving_plate_id: the moving plate ID
        :type moving_plate_id: int
        :param young_crossover_fixed_plate_id: the fixed plate ID after (younger than) the crossover
        :type young_crossover_fixed_plate_id: int
        :param old_crossover_fixed_plate_id: the fixed plate ID before (older than) the crossover
        :type old_crossover_fixed_plate_id: int
        :param young_crossover_rotation_sequence: the enabled time samples after (younger than) the crossover
        :type young_crossover_rotation_sequence: list[GpmlTimeSample]
        :param old_crossover_rotation_sequence: the enabled time samples before (older than) the crossover
        :type old_crossover_rotation_sequence: list[GpmlTimeSample]
        :returns: a :class:`CrossoverType` value
        :rtype: int

        This is the default *crossover_type_function* of :func:`find_crossovers` and :func:`synchronise_crossovers`.
        """
        # The time sample specifying the crossover type (in its description field) is the younger crossover.
        annotated_time_sample_description = young_crossover_rotation_sequence[-1].get_description()
        # If description field is present (not None) and is a non-empty string.
        if annotated_time_sample_description:
            # We should have one of '@xo_ys', '@xo_yf', '@xo_os' or '@xo_of'.
            annotate_index = annotated_time_sample_description.find('@xo_')
            if annotate_index >= 0:
                type_field = annotated_time_sample_description[annotate_index+4 : annotate_index+6]
                if type_field == 'ig':
                    return CrossoverType.ignore
                elif type_field == 'ys':
                    return CrossoverType.synch_old_crossover_and_stages
                elif type_field == 'yf':
                    return CrossoverType.synch_old_crossover_only
                elif type_field == 'os':
                    return CrossoverType.synch_young_crossover_and_stages
                elif type_field == 'of':
                    return CrossoverType.synch_young_crossover_only
        
        return CrossoverType.unknown

    @staticmethod
    def type_from_xo_tags_in_comment_default_xo_ys(
            crossover_time,
            moving_plate_id,
            young_crossover_fixed_plate_id,
            old_crossover_fixed_plate_id,
            young_crossover_rotation_sequence,
            old_crossover_rotation_sequence):
        """type_from_xo_tags_in_comment_default_xo_ys(crossover_time, moving_plate_id, young_crossover_fixed_plate_id, old_crossover_fixed_plate_id, young_crossover_rotation_sequence, old_crossover_rotation_sequence)
        Return the crossover type of the tag in the description of the young crossover pole, or ``CrossoverType.synch_old_crossover_and_stages`` if
        there is no tag.

        :param crossover_time: the crossover time
        :type crossover_time: float
        :param moving_plate_id: the moving plate ID
        :type moving_plate_id: int
        :param young_crossover_fixed_plate_id: the fixed plate ID after (younger than) the crossover
        :type young_crossover_fixed_plate_id: int
        :param old_crossover_fixed_plate_id: the fixed plate ID before (older than) the crossover
        :type old_crossover_fixed_plate_id: int
        :param young_crossover_rotation_sequence: the enabled time samples after (younger than) the crossover
        :type young_crossover_rotation_sequence: list[GpmlTimeSample]
        :param old_crossover_rotation_sequence: the enabled time samples before (older than) the crossover
        :type old_crossover_rotation_sequence: list[GpmlTimeSample]
        :returns: a :class:`CrossoverType` value
        :rtype: int
        """
        # Delegate to default crossover type function.
        crossover_type = CrossoverTypeFunction.type_from_xo_tags_in_comment(
                crossover_time,
                moving_plate_id,
                young_crossover_fixed_plate_id,
                old_crossover_fixed_plate_id,
                young_crossover_rotation_sequence,
                old_crossover_rotation_sequence)
        # Default to @xo_ys type if type is unknown.
        if crossover_type == CrossoverType.unknown:
            crossover_type = CrossoverType.synch_old_crossover_and_stages
        
        return crossover_type

    @staticmethod
    def type_from_xo_tags_in_comment_default_xo_ig(
            crossover_time,
            moving_plate_id,
            young_crossover_fixed_plate_id,
            old_crossover_fixed_plate_id,
            young_crossover_rotation_sequence,
            old_crossover_rotation_sequence):
        """type_from_xo_tags_in_comment_default_xo_ig(crossover_time, moving_plate_id, young_crossover_fixed_plate_id, old_crossover_fixed_plate_id, young_crossover_rotation_sequence, old_crossover_rotation_sequence)
        Return the crossover type of the tag in the description of the young crossover pole, or ``CrossoverType.ignore`` if there is no tag.

        :param crossover_time: the crossover time
        :type crossover_time: float
        :param moving_plate_id: the moving plate ID
        :type moving_plate_id: int
        :param young_crossover_fixed_plate_id: the fixed plate ID after (younger than) the crossover
        :type young_crossover_fixed_plate_id: int
        :param old_crossover_fixed_plate_id: the fixed plate ID before (older than) the crossover
        :type old_crossover_fixed_plate_id: int
        :param young_crossover_rotation_sequence: the enabled time samples after (younger than) the crossover
        :type young_crossover_rotation_sequence: list[GpmlTimeSample]
        :param old_crossover_rotation_sequence: the enabled time samples before (older than) the crossover
        :type old_crossover_rotation_sequence: list[GpmlTimeSample]
        :returns: a :class:`CrossoverType` value
        :rtype: int
        """
        # Delegate to default crossover type function.
        crossover_type = CrossoverTypeFunction.type_from_xo_tags_in_comment(
                crossover_time,
                moving_plate_id,
                young_crossover_fixed_plate_id,
                old_crossover_fixed_plate_id,
                young_crossover_rotation_sequence,
                old_crossover_rotation_sequence)
        # Default to @xo_ig type if type is unknown.
        if crossover_type == CrossoverType.unknown:
            crossover_type = CrossoverType.ignore
        
        return crossover_type


# An enumeration (class with static integers) of crossover results (whether and how they were processed).
class CrossoverResult(object):
    """What :func:`synchronise_crossovers` did with a crossover.

    A value is the second element of each tuple appended to the *crossover_results* argument of
    :func:`synchronise_crossovers`. The values are integers.

    ================================= ==============
    Value                             Description
    ================================= ==============
    CrossoverResult.error             The crossover could not be processed: its type is ``CrossoverType.unknown``, or there is no plate circuit from
                                      the moving plate to the fixed plate being synchronised at the crossover time.
    CrossoverResult.synchronised      The crossover was synchronised: one of its rotation sequences was changed.
    CrossoverResult.not_synchronised  The crossover did not need synchronising. Its two rotation sequences already matched at the crossover time, to
                                      within the *crossover_threshold_degrees* if that was specified.
    CrossoverResult.ignored           The crossover was ignored because its type is ``CrossoverType.ignore``.
    ================================= ==============

    .. seealso:: :ref:`pygplates_primer_synchronising_crossovers` in the *Primer* documentation.
    """
    error = 0             # Crossover was not processed due to an error (eg, crossover type was unknown, or no plate circuit).
    synchronised = 1      # Crossover was synchronised.
    not_synchronised = 2  # Crossover did not need synchronisation (was already in-synch).
    ignored = 3           # Crossover was ignored (since crossover type was 'ignore').


Crossover = _namedtuple("Crossover",
    "type "
    "time "
    "moving_plate_id "
    "young_crossover_fixed_plate_id "
    "old_crossover_fixed_plate_id "
    "young_crossover_rotation_sequence "
    "old_crossover_rotation_sequence ")

Crossover.__doc__ = """A named tuple describing the change of a moving plate from one fixed plate to another at a geological time.

Crossovers are returned by :func:`find_crossovers`. *Young* means after the crossover (more recent, smaller time values)
and *old* means before the crossover (less recent, larger time values).

=================================== ================================ ==============
Name                                Type                             Description
=================================== ================================ ==============
*type*                              int                              How to synchronise the crossover. One of the values of :class:`CrossoverType`.
*time*                              float                            The crossover time.
*moving_plate_id*                   int                              The moving plate ID.
*young_crossover_fixed_plate_id*    int                              The fixed plate ID after (younger than) the crossover.
*old_crossover_fixed_plate_id*      int                              The fixed plate ID before (older than) the crossover.
*young_crossover_rotation_sequence* list of :class:`GpmlTimeSample`  The *enabled* time samples of the rotation sequence after (younger than) the
                                                                     crossover, ordered from young to old. The last sample is at the crossover time.
*old_crossover_rotation_sequence*   list of :class:`GpmlTimeSample`  The *enabled* time samples of the rotation sequence before (older than) the
                                                                     crossover, ordered from young to old. The first sample is at the crossover time.
=================================== ================================ ==============

Each sequence has at least one time sample, and each time sample contains a :class:`GpmlFiniteRotation`.
The time samples belong to the rotation features, so changing one changes its rotation feature.

.. seealso:: :ref:`pygplates_primer_crossovers` in the *Primer* documentation.
"""


def find_crossovers(
        rotation_features,
        crossover_filter=None,
        crossover_type_function=CrossoverTypeFunction.type_from_xo_tags_in_comment):
    """find_crossovers(rotation_features, [crossover_filter], \
    [crossover_type_function=CrossoverTypeFunction.type_from_xo_tags_in_comment])
    Find crossovers in rotation features.

    :param rotation_features: A rotation feature collection, or rotation filename, or rotation feature, or sequence of rotation features, or a
      sequence (eg, ``list`` or ``tuple``) of any combination of those four types
    :type rotation_features: FeatureCollection, or str, or os.PathLike, or Feature, or sequence of Feature, or sequence of any combination of those
      four types

    :param crossover_filter: A predicate function to determine which crossovers to return
    :type crossover_filter: callable (accepting single Crossover argument), or None

    :param crossover_type_function: A function that determines the type of each crossover, or a :class:`CrossoverType` value to give every crossover
      that type - a function accepts the arguments (crossover_time, moving_plate_id, young_crossover_fixed_plate_id, old_crossover_fixed_plate_id,
      young_crossover_rotation_sequence, old_crossover_rotation_sequence) and returns a :class:`CrossoverType` value - default is
      :meth:`CrossoverTypeFunction.type_from_xo_tags_in_comment`
    :type crossover_type_function: callable, or int (a CrossoverType value)

    :returns: A list of crossovers sorted by time, from most recent (youngest) to least recent (oldest)
    :rtype: list[Crossover]

    A crossover occurs when the motion of a (moving) plate crosses over from one (fixed) plate to move relative
    to another (fixed) plate at a particular geological time. To find them, the rotation sequences of each moving plate
    are put in order of the time of their youngest *enabled* time sample. A crossover is found where two sequences next
    to each other in that order:

    * have different fixed plate IDs, and
    * meet at one time (the oldest *enabled* time sample of the younger sequence has the same time as the youngest
      *enabled* time sample of the older one).

    Only sequences next to each other are compared, so a sequence that overlaps a crossover in time can hide it
    (see :ref:`pygplates_primer_overlapping_sequences` in the *Primer* documentation).

    A rotation feature has a :class:`feature type<FeatureType>` of `total reconstruction sequence
    <http://www.earthbyte.org/Resources/GPGIM/public/#TotalReconstructionSequence>`_ and contains a time sequence
    of :class:`finite rotations<GpmlFiniteRotation>` (see :meth:`total reconstruction pole<Feature.get_total_reconstruction_pole>`)
    for a specific fixed/moving plate pair. In some cases a single moving/fixed rotation sequence is separated
    into two (or more) rotation features in the rotation file. These are joined, so each rotation sequence of
    a :class:`Crossover` can contain the time samples of more than one rotation feature.

    .. note:: Modifying the time samples in the returned crossovers will modify the :class:`finite rotations<GpmlFiniteRotation>`
       in the rotation features. This is what happens if the returned crossovers are passed into :func:`synchronise_crossovers`.
       The modified rotation features can then be used to create a new :class:`RotationModel` with updated rotations.

    If any rotation filenames are specified then this method uses :class:`FeatureCollection` internally to read the rotation files.

    Find all crossovers in a rotation file where crossover types are determined by ``@xo_`` tags
    in the young crossover description/comment:
    ::

      crossovers = pygplates.find_crossovers('rotations.rot')
      for crossover in crossovers:
          print('Crossover time: %f' % crossover.time)
          print('Crossover moving plate ID: %d' % crossover.moving_plate_id)
          print('Crossover younger fixed plate ID: %d' % crossover.young_crossover_fixed_plate_id)
          print('Crossover older fixed plate ID: %d' % crossover.old_crossover_fixed_plate_id)
          print('Crossover younger pole (lat, lon) and angle: %f, %f, %f' %
              crossover.young_crossover_rotation_sequence[-1].get_value()
                  .get_finite_rotation().get_lat_lon_euler_pole_and_angle_degrees())
          print('Crossover older pole (lat, lon) and angle: %f, %f, %f' %
              crossover.old_crossover_rotation_sequence[0].get_value()
                  .get_finite_rotation().get_lat_lon_euler_pole_and_angle_degrees())

    Find crossovers affecting moving plate 801 assuming all crossovers are of type
    ``CrossoverType.synch_old_crossover_and_stages``:
    ::

      crossovers_801 = pygplates.find_crossovers(
          rotation_feature_collection,
          lambda crossover: crossover.moving_plate_id==801,
          pygplates.CrossoverType.synch_old_crossover_and_stages)

    .. seealso:: :ref:`pygplates_primer_crossovers` in the *Primer* documentation.

    .. versionchanged:: 0.44
       Filenames can be `os.PathLike <https://docs.python.org/3/library/os.html#os.PathLike>`_
       (such as `pathlib.Path <https://docs.python.org/3/library/pathlib.html>`_) in addition to strings.
    """
    
    # Use helper class to convert 'rotation_features' argument to a list of features.
    rotation_features = FeaturesFunctionArgument(rotation_features)
    
    # If crossover-type function is one of the crossover types themselves then
    # wrap in a function that returns that type...
    if CrossoverType._is_valid(crossover_type_function):
        # Convert crossover type to a function returning that crossover type.
        # Use partial to avoid lambda function referencing itself.
        crossover_type_function = _partial(lambda *args: args[0], crossover_type_function)
    # ...else it's a function so leave it as it is.
    
    # A 'dict' to map each moving plate to a list of total reconstruction poles
    # (one per moving/fixed plate pair)
    total_reconstruction_poles_by_moving_plate = {}
    
    # Get the moving/fixed total reconstruction poles.
    for rotation_feature in rotation_features.get_features():
        total_reconstruction_pole = rotation_feature.get_total_reconstruction_pole()
        # If the current feature is a valid rotation feature...
        if total_reconstruction_pole:
            fixed_plate_id, moving_plate_id, rotation_sequence = total_reconstruction_pole
            
            # Get the enabled rotation time samples - ignore disabled samples.
            rotation_sequence = rotation_sequence.get_enabled_time_samples()
            # If no time samples are enabled for some reason then skip.
            if not rotation_sequence:
                continue
            
            # Each moving plate has a list of fixed plates.
            fixed_plate_rotation_sequences = total_reconstruction_poles_by_moving_plate.setdefault(moving_plate_id, [])
            fixed_plate_rotation_sequences.append((fixed_plate_id, rotation_sequence))
    
    crossovers = []
    
    # Iterate over the moving plates.
    for moving_plate_id, fixed_plate_rotation_sequences in total_reconstruction_poles_by_moving_plate.items():
        # Only one fixed plate means no crossovers for the current moving plate.
        if len(fixed_plate_rotation_sequences) == 1:
            continue
        
        # Sort the fixed plate rotation sequences by the time of the first sample in each rotation sequence.
        # If two sequences have the same start time then put the shorter sequence before the longer one.
        # This puts a single-sample sequence before a multiple-sample sequence which makes subsequent
        # merging of adjacent sequences easier.
        # This ordering is achieved using a 2-tuple key where the begin time is the first element and
        # the sequence length is the second.
        fixed_plate_rotation_sequences.sort(
            key = lambda sequence: 
                (GeoTimeInstant(sequence[1][0].get_time()),
                sequence[1][-1].get_time() - sequence[1][0].get_time()))
        
        # Merge any adjacent sequences with the same moving/fixed plate IDs into a single contiguous sequence
        # (note: we only need to test fixed plate IDs since they all have the same moving plate ID).
        # If we don't then crossover fixes (that preserve stage rotations through a sequence)
        # will not get propagated right through.
        rotation_sequence_index = 0
        while rotation_sequence_index < len(fixed_plate_rotation_sequences) - 1:
            young_fixed_plate_id, young_rotation_sequence = fixed_plate_rotation_sequences[rotation_sequence_index]
            old_fixed_plate_id, old_rotation_sequence = fixed_plate_rotation_sequences[rotation_sequence_index + 1]
            
            if young_fixed_plate_id == old_fixed_plate_id:
                # If the time of the last sample of the young sequence matches the time of
                # the first sample of the old sequence then we can join them into one sequence.
                #
                # We use the tolerance built into GeoTimeInstant for equality comparison.
                # Avoids precision issues of directly comparing floating-point numbers for equality.
                if (GeoTimeInstant(young_rotation_sequence[-1].get_time()) ==
                    GeoTimeInstant(old_rotation_sequence[0].get_time())):
                    
                    # Combine the young and old rotation sequences.
                    fixed_plate_rotation_sequences[rotation_sequence_index] = (
                        young_fixed_plate_id,
                        young_rotation_sequence + old_rotation_sequence)
                    
                    # Remove the old rotation sequence that was joined with the young one.
                    del fixed_plate_rotation_sequences[rotation_sequence_index + 1]
                    
                    # Note that we don't increment 'rotation_sequence_index' because we want to
                    # test it with the next sequence (if any).
                    continue
            
            rotation_sequence_index += 1
        
        # Find the crossovers (if any).
        for rotation_sequence_index in range(0, len(fixed_plate_rotation_sequences) - 1):
            young_fixed_plate_id, young_rotation_sequence = fixed_plate_rotation_sequences[rotation_sequence_index]
            old_fixed_plate_id, old_rotation_sequence = fixed_plate_rotation_sequences[rotation_sequence_index + 1]
            
            if young_fixed_plate_id != old_fixed_plate_id:
                # If the time of the last sample of the young sequence matches the time of
                # the first sample of the old sequence then we've found a crossover.
                #
                # We use the tolerance built into GeoTimeInstant for equality comparison.
                # Avoids precision issues of directly comparing floating-point numbers for equality.
                if (GeoTimeInstant(young_rotation_sequence[-1].get_time()) ==
                    GeoTimeInstant(old_rotation_sequence[0].get_time())):
                    
                    crossover_time = old_rotation_sequence[0].get_time()
                    
                    # Determine the type of crossover.
                    crossover_type = crossover_type_function(
                        crossover_time,
                        moving_plate_id,
                        young_fixed_plate_id,
                        old_fixed_plate_id,
                        young_rotation_sequence,
                        old_rotation_sequence)
                    
                    # Create the actual Crossover class instance.
                    crossover = Crossover(
                        crossover_type,
                        crossover_time,
                        moving_plate_id,
                        young_fixed_plate_id,
                        old_fixed_plate_id,
                        young_rotation_sequence,
                        old_rotation_sequence)
                    # If caller is filtering crossovers then append crossover conditionally.
                    if not crossover_filter or crossover_filter(crossover):
                        crossovers.append(crossover)
    
    # Sort the list of crossovers by time.
    crossovers.sort(key = lambda crossover: crossover.time)
    
    return crossovers


def synchronise_crossovers(
        rotation_features,
        crossover_filter=None,
        crossover_threshold_degrees=None,
        crossover_type_function=CrossoverTypeFunction.type_from_xo_tags_in_comment,
        crossover_results=None):
    """synchronise_crossovers(rotation_features, [crossover_filter], [crossover_threshold_degrees], \
    [crossover_type_function=CrossoverTypeFunction.type_from_xo_tags_in_comment], [crossover_results])
    Synchronise crossovers in rotation features.

    :param rotation_features: A rotation feature collection, or rotation filename, or rotation feature, or sequence of rotation features, or a
      sequence (eg, ``list`` or ``tuple``) of any combination of those four types - all features are used as input and output
    :type rotation_features: FeatureCollection, or str, or os.PathLike, or Feature, or sequence of Feature, or sequence of any combination of those
      four types

    :param crossover_filter: Optional predicate function (accepting a single crossover argument) that determines which crossovers (in
      *rotation_features*) to synchronise, or an optional iterable of crossovers (in any order) to synchronise, found in the same *rotation_features*
      (see below) - if nothing is specified then all crossovers (in *rotation_features*) are synchronised
    :type crossover_filter: callable (accepting single Crossover argument), or iterable of Crossover, or None

    :param crossover_threshold_degrees: If specified then a crossover is synchronised only if the pole latitude, pole longitude or angle of the
      crossover rotation that would be changed differs from its synchronised value by more than this amount
    :type crossover_threshold_degrees: float, or None

    :param crossover_type_function: A function that determines the type of each crossover, or a :class:`CrossoverType` value to give every crossover
      that type (see :func:`find_crossovers`) - default is :meth:`CrossoverTypeFunction.type_from_xo_tags_in_comment` - can also be ``None`` if
      *crossover_filter* is an iterable (since it then gets ignored)
    :type crossover_type_function: callable, or int (a CrossoverType value), or None

    :param crossover_results: If specified then a tuple of (:class:`Crossover`, :class:`CrossoverResult` value) is appended for each filtered
      crossover - the appended tuples are sorted by crossover time - default is None
    :type crossover_results: list[tuple[Crossover, int]], or None

    :returns: True on success. False if the type of any crossover is ``CrossoverType.unknown``, or if there is no plate circuit from the moving plate
      of any crossover to its synchronised crossover's fixed plate at the crossover time (either of which generates a ``CrossoverResult.error`` in
      *crossover_results*, if specified, and leaves that crossover's time samples unchanged). Also returns False if unable to synchronise all
      crossovers due to an infinite cycle between crossovers. In all cases (success or failure) as many crossovers as possible are synchronised in the
      rotation features, which are written back to their rotation files (if any) only if at least one crossover was synchronised.
    :rtype: bool
    :raises ValueError: if *crossover_filter* is a non-empty iterable of crossovers and *rotation_features* has no features other than those loaded
      from filenames (so the crossovers can't have been found in them)

    A crossover occurs when the motion of a (moving) plate crosses over from one (fixed) plate to move relative
    to another (fixed) plate at a particular geological time. Synchronising a crossover involves adjusting the finite rotations
    before (older) the crossover to match the finite rotation after (younger) the crossover, or vice versa depending on
    the :class:`type<CrossoverType>` of crossover.

    .. note:: *rotation_features* should contain all features that directly or indirectly affect the crossovers to be
       synchronised (typically *rotation_features* is one or more rotation files), otherwise crossovers may not be correctly synchronised.

    Synchronising crossovers results in modifications to *rotation_features*.
    The modified rotation features can then be used to create a new :class:`RotationModel` with updated rotations.
    If any filenames are specified in *rotation_features* then the modified feature collection(s) (containing synchronised crossovers)
    that are associated with those files are written back out to those same files. They are written only if at least one
    crossover was synchronised (otherwise the files are left untouched).
    :class:`FeatureCollection` is used internally to read/write feature collections from/to those files.

    *crossover_filter* can optionally be used to limit (or specify) the crossovers to synchronise. It can either be a predicate function
    (accepting a single crossover argument) or an iterable of crossovers (eg, a list). If *crossover_filter* is not specified then all
    crossovers (found using :func:`find_crossovers` on *rotation_features*) will be synchronised. If *crossover_filter* is a
    predicate function then only those crossovers (found using :func:`find_crossovers` on *rotation_features*) that pass the
    predicate test will be synchronised. If *crossover_filter* is an iterable of crossovers then only those crossovers will be
    synchronised (and you must ensure that both the young and old sequences in each crossover have at least one enabled time sample
    otherwise the crossover can't really be a crossover).

    .. note:: The crossovers in *crossover_filter* must have been found (eg, with :func:`find_crossovers`) in the same feature objects
       as *rotation_features*, since it is their time samples that are changed. A filename is loaded afresh by each call,
       so load a rotation file once (eg, as a :class:`FeatureCollection`) and pass it to both functions, rather than passing
       its filename to each. ``ValueError`` is raised if all of *rotation_features* are filenames.

    .. note:: *crossover_type_function* is ignored if *crossover_filter* is an iterable of crossovers (since the crossover types are already known).

    *crossover_threshold_degrees* can optionally be used to synchronise (fix) only those crossovers where the
    crossover rotation that would be changed differs from its synchronised value by more than this amount
    (in pole latitude, pole longitude or angle). This is
    useful since some PLATES rotation files are typically only accurate to 2 decimal places (or threshold of 0.01).

    Synchronise all crossovers found in a rotation file (and save modifications back to the same rotation file)
    where crossover types are determined by ``@xo_`` tags in the young crossover description/comment:
    ::

      pygplates.synchronise_crossovers('rotations.rot')

    Synchronise crossovers between present day and 20Ma found in a PLATES rotation file that has rotation
    latitudes, longitudes and angles rounded to 2 decimal places (and save modifications back to the same
    rotation file) assuming all crossovers are of type ``CrossoverType.synch_old_crossover_and_stages``:
    ::

      crossover_results = []
      pygplates.synchronise_crossovers(
          'rotations.rot',
          lambda crossover: crossover.time <= 20,
          0.01, # Equivalent to 2 decimal places
          pygplates.CrossoverType.synch_old_crossover_and_stages,
          crossover_results)
      print('Fixed %d crossovers' % sum(
          1 for result in crossover_results if result[1]==pygplates.CrossoverResult.synchronised))

    .. seealso:: :ref:`pygplates_primer_synchronising_crossovers` in the *Primer* documentation.

    .. versionchanged:: 0.44
       Filenames can be `os.PathLike <https://docs.python.org/3/library/os.html#os.PathLike>`_
       (such as `pathlib.Path <https://docs.python.org/3/library/pathlib.html>`_) in addition to strings.

    .. versionchanged:: 1.1
       Raises ``ValueError`` for a sequence of crossovers when all of *rotation_features* are filenames.
    """

    # Use helper class to convert 'rotation_features' argument to a list of features.
    rotation_features = FeaturesFunctionArgument(rotation_features)

    # Also note that using 'FeaturesFunctionArgument' for 'rotation_features' ensures that the rotation features
    # are not getting reloaded (from files, if any) at each iteration of the crossovers loop (into RotationModel).
    # If we passed files (if any) directly to RotationModel then we'd be forced to write the modifications back
    # out to file for each iteration of the crossovers loop.
    rotation_feature_sequence = rotation_features.get_features()
    
    # Make sure threshold is a number.
    if crossover_threshold_degrees is not None:
        crossover_threshold_degrees = float(crossover_threshold_degrees)

    # If caller specified a sequence of crossovers then use them, otherwise find them in the rotation features.
    if hasattr(crossover_filter, '__iter__'):
        # Sort the sequence of crossovers by time since more recent crossovers typically affect
        # crossovers further in the past since crossover types tend to be
        # CrossoverType.CrossoverType.synch_old_crossover_and_stages and
        # CrossoverType.synch_old_crossover_and_stages.
        # This means we'll process crossovers from most recent to least recent.
        # We use builtin function 'sorted' since we don't know whether 'crossover_filter' iterable is a list or not.
        crossovers = sorted(crossover_filter, key = lambda crossover: crossover.time)

        # The time samples in the crossovers are what gets synchronised, so the crossovers must have been found in
        # these rotation features. But a filename is loaded afresh by each call (in 'FeaturesFunctionArgument'), so if
        # every rotation feature came from a filename then the crossovers were found in another copy of them. Their
        # time samples would then be changed, and these features (and files) left as they were, while the results
        # reported the crossovers synchronised. A mix of filenames and features can't be checked this way, but this
        # catches passing the same filename to 'find_crossovers()' and here. (It also catches having no rotation
        # features other than those loaded from filenames, eg none at all, which can't hold the crossovers either.)
        if crossovers and len(rotation_feature_sequence) == sum(
                len(feature_collection) for feature_collection, _ in rotation_features.get_files()):
            raise ValueError(
                    'The crossovers must be found in the same rotation features that are synchronised, but no '
                    'rotation feature was given other than those loaded from filenames by this call (if any). '
                    'Load the rotation files once (eg, as a FeatureCollection) and pass the same features to '
                    'find_crossovers() and here.')
    else: # ...'crossover_filter' is None or a callable...
        # The returned sequence is already sorted by time.
        crossovers = find_crossovers(rotation_feature_sequence, crossover_filter, crossover_type_function)
        
    # Create a list of crossover results if requested.
    if crossover_results is not None:
        # Initialise caller's list to all crossovers passed (were not synchronised).
        # We'll change this as needed during crossover iteration.
        crossover_results_first_index = len(crossover_results) # First crossover result in case list has previous results.
        crossover_results.extend((crossover, CrossoverResult.not_synchronised) for crossover in crossovers)
    
    # If any crossovers cannot be processed (has unknown crossover type) then this will get set to False.
    success = True
    
    # Prepare the crossovers before processing them in iterations.
    # This avoids repeating redundant work at each iteration.
    CrossoverInfo = _namedtuple("CrossoverInfo",
        "crossover crossover_index "
        "disabled_samples_at_crossover_time "
        "synchronised_samples_at_crossover_time "
        "synchronised_samples_not_at_crossover_time "
        "synchronised_fixed_plate_id")
    crossover_infos = []
    for crossover_index, crossover in enumerate(crossovers):
        # One of the younger or older will be the preserved crossover and the other synchronised.
        # This depends on the crossover type.
        #
        # Get the synchronised-crossover rotation enabled time samples.
        # Note: there must be at least one enabled time sample otherwise we wouldn't have found this crossover.
        if crossover.type == CrossoverType.unknown:
            # Record that we were unable to process the crossover - this will be the same at each iteration.
            success = False
            if crossover_results is not None:
                crossover_results[crossover_results_first_index + crossover_index] = (crossover, CrossoverResult.error)
            continue
        elif crossover.type == CrossoverType.ignore:
            # Record the crossover result state (if any) as 'ignored'.
            if crossover_results is not None:
                crossover_results[crossover_results_first_index + crossover_index] = (crossover, CrossoverResult.ignored)
            continue
        elif CrossoverType._synch_old_crossover(crossover.type):
            synchronised_time_samples = crossover.old_crossover_rotation_sequence
            synchronised_fixed_plate_id = crossover.old_crossover_fixed_plate_id
            preserved_fixed_plate_id = crossover.young_crossover_fixed_plate_id
        else: # sync young crossover...
            # Reverse the sequence so that the first time sample is the crossover and the rest have decreasing times.
            synchronised_time_samples = crossover.young_crossover_rotation_sequence[::-1]
            synchronised_fixed_plate_id = crossover.young_crossover_fixed_plate_id
            preserved_fixed_plate_id = crossover.old_crossover_fixed_plate_id
        
        crossover_geo_time = GeoTimeInstant(crossover.time)
        
        # Find the first sample that is different than the crossover time.
        # We do this in case there are duplicate rotations - for example if there is a single-sample
        # rotation sequence and a multiple-sample rotation sequence with a common sample - note that
        # these have been merged (by 'find_crossovers()') into the one sequence we see but that
        # one sequence still contains the duplicate rotations to ensure that all the original
        # unmerged sequences/features get modified/synchronised.
        # Ideally the input rotations shouldn't be like that since it's essentially overlapping,
        # but some rotation files are like this.
        # We do however assume that any duplicate crossover rotations are actually the same rotation.
        # If they're not then the input data is already malformed.
        index_of_first_sample_not_at_crossover_time = 1
        while index_of_first_sample_not_at_crossover_time < len(synchronised_time_samples):
            if crossover_geo_time != synchronised_time_samples[index_of_first_sample_not_at_crossover_time].get_time():
                break
            index_of_first_sample_not_at_crossover_time += 1
        
        # If the crossover type requires synchronising of the stage rotations then separate out those
        # finite rotations requiring stage rotation synchronisation.
        if CrossoverType._synch_stages(crossover.type):
            synchronised_samples_not_at_crossover_time = synchronised_time_samples[index_of_first_sample_not_at_crossover_time:]
        else:
            synchronised_samples_not_at_crossover_time = []
        
        # Separate out those finite rotations requiring stage rotation synchronisation at the crossover time.
        synchronised_samples_at_crossover_time = synchronised_time_samples[:index_of_first_sample_not_at_crossover_time]
        
        # Find all rotation samples at the crossover time that need to be disabled.
        #
        # This is done so that later on we can calculate the correct synchronised-crossover rotation (to match
        # the preserved-crossover rotation) without the previous synchronised-crossover rotation interfering
        # (or any other spurious crossovers at the crossover time with the same moving plate but a different
        # fixed plate than the young or old crossover sequence).
        # In other words, we don't want to take the plate circuit path through the synchronised-crossover
        # fixed plate - instead we want to take the path through the preserved-crossover fixed plate.
        disabled_samples_at_crossover_time = synchronised_samples_at_crossover_time[:] # copy the list
        
        # Look for crossovers with the same moving plate and crossover time but with
        # a young and/or old plate ID different than our preserved plate ID.
        # We can rely on the fact that the list of crossovers is sorted by crossover time
        # (ie, only need to search nearby crossovers in the list).
        #
        # An example of why this is needed is the following rotation file lines:
        #
        # 960  50.0  38.7  174.9  -89.19  934
        # 960 110.0  38.7  174.9  -89.19  934
        # 960 110.0  44.4 -167.2  -82.82  927
        # 960 110.0   0.0    0.0     0.0  919
        # 960 200.0   0.0    0.0     0.0  919
        #
        # ...where the spurious moving/fixed sample 960/927 creates this problem at 110Ma.
        # For example, if the 960/927->960/919 crossover is processed to synchronise 960/919 then
        # we need to disable both the 960/919 sample and the 960/934 sample - the 960/927 sample
        # is preserved since it's used to determine the crossover adjustment.
        #
        # Note: It doesn't matter if we add the same sample more than once because they're only
        # getting disabled/enabled (so disabling twice is fine and then enabling twice is also fine).
        #
        for pre_crossover_index in range(crossover_index-1, -1, -1): # [crossover_index-1, ..., 0]
            pre_crossover = crossovers[pre_crossover_index]
            if crossover_geo_time != pre_crossover.time:
                # The list of crossovers is sorted by time so we can stop searching now.
                break
            if pre_crossover.moving_plate_id == crossover.moving_plate_id:
                if pre_crossover.young_crossover_fixed_plate_id != preserved_fixed_plate_id:
                    # Add those samples matching the crossover time.
                    disabled_samples_at_crossover_time.extend(
                        pre_time_sample for pre_time_sample in pre_crossover.young_crossover_rotation_sequence
                                if crossover_geo_time == pre_time_sample.get_time())
                if pre_crossover.old_crossover_fixed_plate_id != preserved_fixed_plate_id:
                    # Add those samples matching the crossover time.
                    disabled_samples_at_crossover_time.extend(
                        pre_time_sample for pre_time_sample in pre_crossover.old_crossover_rotation_sequence
                                if crossover_geo_time == pre_time_sample.get_time())
        for post_crossover_index in range(crossover_index+1, len(crossovers)): # [crossover_index+1, ...]
            post_crossover = crossovers[post_crossover_index]
            if crossover_geo_time != post_crossover.time:
                # The list of crossovers is sorted by time so we can stop searching now.
                break
            if post_crossover.moving_plate_id == crossover.moving_plate_id:
                if post_crossover.young_crossover_fixed_plate_id != preserved_fixed_plate_id:
                    # Add those samples matching the crossover time.
                    disabled_samples_at_crossover_time.extend(
                        post_time_sample for post_time_sample in post_crossover.young_crossover_rotation_sequence
                                if crossover_geo_time == post_time_sample.get_time())
                if post_crossover.old_crossover_fixed_plate_id != preserved_fixed_plate_id:
                    # Add those samples matching the crossover time.
                    disabled_samples_at_crossover_time.extend(
                        post_time_sample for post_time_sample in post_crossover.old_crossover_rotation_sequence
                                if crossover_geo_time == post_time_sample.get_time())
        
        crossover_info = CrossoverInfo(
            crossover,
            crossover_index,
            disabled_samples_at_crossover_time,
            synchronised_samples_at_crossover_time,
            synchronised_samples_not_at_crossover_time,
            synchronised_fixed_plate_id)
        crossover_infos.append(crossover_info)
    
    # Perform up to a maximum number of iterations over all the crossovers until there are no remaining
    # crossovers to synchronise. If this is exceeded then it's likely there was an infinite cycle.
    iteration = 0
    synchronised_any_crossovers = False
    while iteration < _MAX_CROSSOVER_ITERATIONS:
        synchronised_crossovers_in_current_iteration = False
        for crossover_info in crossover_infos:
            # Temporarily disable all sample(s) at the crossover time that need disabling.
            # Note that this disables it directly in the rotation sequence/feature.
            # This is done so we can calculate the correct synchronised-crossover rotation (to match
            # the preserved-crossover rotation) without the previous synchronised-crossover rotation interfering
            # (or any other spurious crossovers at the crossover time with the same moving plate but a different
            # fixed plate than the young or old crossover sequence).
            # In other words, we don't want to take the plate circuit path through the synchronised-crossover
            # fixed plate - instead we want to take the path through the preserved-crossover fixed plate.
            for time_sample in crossover_info.disabled_samples_at_crossover_time:
                time_sample.set_disabled()
            
            # Note that the rotation model will include the crossover modifications made so far because
            # the modifications were made to the properties of the rotation features that we're passing
            # into the rotation model here.
            # So it is important that this RotationModel is created *inside* the loop over crossovers.
            #
            # Also rotation modifications up to this point include the disabled synchronised-crossover time sample.
            # This ensures the rotation model does not take the synchronised-crossover rotation into account.
            rotation_model = RotationModel(rotation_feature_sequence)
            
            # The preserved-crossover is correct and we want to adjust the synchronised-crossover to match.
            # So we get the rotation relative to the synchronised-crossover fixed plate at the crossover time
            # (but with the synchronised-crossover time sample disabled above).
            current_synchronised_crossover_moving_fixed_relative_rotation = rotation_model.get_rotation(
                crossover_info.crossover.time,
                crossover_info.crossover.moving_plate_id,
                # Note: Setting anchor plate instead of fixed plate in case there's no plate circuit path
                # from plate zero (default anchor plate) to moving or fixed plates (see pygplates API docs)...
                anchor_plate_id=crossover_info.synchronised_fixed_plate_id,
                # No plate circuit from the moving plate to the synchronised-crossover fixed plate at the
                # crossover time gives None (rather than an identity rotation, which would then be written
                # as the synchronised-crossover rotation).
                use_identity_for_missing_plate_ids=False)
            
            # Now that we've obtained the current synchronised-crossover rotation we can re-enable the
            # sample(s) at the crossover time that we disabled above.
            for time_sample in crossover_info.disabled_samples_at_crossover_time:
                time_sample.set_enabled()

            # If there's no plate circuit then leave this crossover's time samples untouched and record an error
            # (eg, the preserved-crossover sequence has only one enabled time sample, which the rotation model ignores).
            if current_synchronised_crossover_moving_fixed_relative_rotation is None:
                success = False
                if crossover_results is not None:
                    crossover_results[crossover_results_first_index + crossover_info.crossover_index] = (
                        crossover_info.crossover, CrossoverResult.error)
                continue
            
            # The previous synchronised-crossover rotation.
            previous_synchronised_crossover_moving_fixed_relative_rotation = (
                    crossover_info.synchronised_samples_at_crossover_time[0].get_value().get_finite_rotation())
            
            # Skip synchronising crossover if no adjustment is needed.
            #
            # Note that we don't record the crossover result state (if any) as 'not_synchronised' because the same
            # crossover may have been synchronised on a previous iteration and we want to keep that result.
            if FiniteRotation.are_equal(
                    previous_synchronised_crossover_moving_fixed_relative_rotation,
                    current_synchronised_crossover_moving_fixed_relative_rotation,
                    crossover_threshold_degrees):
                continue
            
            # Record that the crossover was synchronised.
            synchronised_crossovers_in_current_iteration = True
            synchronised_any_crossovers = True
            if crossover_results is not None:
                crossover_results[crossover_results_first_index + crossover_info.crossover_index] = (
                    crossover_info.crossover, CrossoverResult.synchronised)
            
            # Change the rotation time sample(s) at the crossover time.
            # This is the first sample(s) if old crossover sequence or last sample(s) if young crossover sequence.
            for time_sample in crossover_info.synchronised_samples_at_crossover_time:
                time_sample.get_value().set_finite_rotation(current_synchronised_crossover_moving_fixed_relative_rotation)
            
            # If the crossover type requires synchronising of the stage rotations then apply crossover adjustment.
            if crossover_info.synchronised_samples_not_at_crossover_time:
                # Determine the crossover adjustment to apply to all young or old crossover time samples.
                # Whether it's applied to the younger or older crossover is determined by the crossover type.
                #
                # The preserved-crossover total rotation at time t2 (assuming t2 is a crossover time):
                #   R(0->t2, Fp->M)
                # The previous synchronised-crossover total rotation at time t2:
                #   R(0->t2, Fn->M)
                # The current synchronised-crossover total rotation at time t2:
                #   R'(0->t2, Fn->M)
                #
                # The previous synchronised-crossover (Fn->M) total rotation at a younger or older time t is composed as:
                #   R(0->t) = R(t2->t) * R(0->t2)
                # The stage pole from t2->t:
                #   R(t2->t) = R(0->t) * inverse[R(0->t2)]
                # The current synchronised-crossover total rotation at a younger or older time t is composed as:
                #   R'(0->t) = R(t2->t) * R'(0->t2)
                # Which, using the stage pole above to replace 'R(t2->t)', is:
                #   R'(0->t) = R(0->t) * inverse[R(0->t2)] * R'(0->t2)
                #            = R(0->t) * crossover_adjustment
                # So each synchronised total pole gets post-multiplied by a constant crossover adjustment of:
                #   crossover_adjustment = inverse[R(0->t2)] * R'(0->t2)
                #
                # Note that this is the same regardless of whether the synchronised crossover is younger or older.
                #
                crossover_adjustment = (previous_synchronised_crossover_moving_fixed_relative_rotation.get_inverse() *
                        current_synchronised_crossover_moving_fixed_relative_rotation)
                
                # Change the remaining rotation time samples such that their stage rotations are preserved.
                #
                # Note that if the stage poles of the young crossover sequence are being preserved then
                # we are advancing towards present day and we will likely end up with a non-zero present
                # day rotation (if sequence goes all the way back to present day).
                for time_sample in crossover_info.synchronised_samples_not_at_crossover_time:
                    # Get, adjust and set rotation.
                    rotation = time_sample.get_value().get_finite_rotation()
                    rotation = rotation * crossover_adjustment
                    time_sample.get_value().set_finite_rotation(rotation)
        
        # If no crossovers required synchronisation in the current iteration then break out of the iteration loop.
        if not synchronised_crossovers_in_current_iteration:
            break
        
        iteration += 1
    
    # If we exceeded the maximum number of iterations then it's likely there was an infinite cycle
    # and so not all crossovers will be synchronised.
    if iteration == _MAX_CROSSOVER_ITERATIONS:
        success = False
    
    # If any rotation features came from files then write those feature collections back out to the same files.
    # But only if a crossover was synchronised (the rotation features are unchanged otherwise, and writing
    # would still re-lay-out the files).
    #
    # Only interested in those feature collections that came from files (have filenames).
    rotation_files = rotation_features.get_files()
    if synchronised_any_crossovers and rotation_files:
        for feature_collection, filename in rotation_files:
            # This can raise OpenFileForWritingError if file is not writable.
            feature_collection.write(filename)

    return success
