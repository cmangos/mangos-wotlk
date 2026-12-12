/*
 * This file is part of the CMaNGOS Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#ifndef TRANSPORTS_H
#define TRANSPORTS_H

#include "Entities/GameObject.h"
#include "Maps/TransportMgr.h"

#include <map>
#include <set>

typedef std::set<WorldObject*> PassengerSet;

class GenericTransport : public GameObject
{
    public:
        GenericTransport() : m_passengerTeleportIterator(m_passengers.end()), m_pathProgress(0), m_movementStarted(0), m_stopped(false){}
        bool AddPassenger(WorldObject* passenger, bool adjustCoords = true);
        bool RemovePassenger(WorldObject* passenger);
        bool AddPetToTransport(Unit* passenger, Pet* pet);
        bool HasPassenger(WorldObject const* passenger) const;

        void UpdatePosition(float x, float y, float z, float o);
        void UpdatePassengerPosition(WorldObject* object);

        typedef std::set<Player*> PlayerSet;
        PassengerSet& GetPassengers() { return m_passengers; }

        /// This method transforms supplied transport offsets into global coordinates
        void CalculatePassengerPosition(float& x, float& y, float& z, float* o = nullptr) const
        {
            CalculatePassengerPosition(x, y, z, o, GetPositionX(), GetPositionY(), GetPositionZ(), GetOrientation());
        }

        /// This method transforms supplied global coordinates into local offsets
        void CalculatePassengerOffset(float& x, float& y, float& z, float* o = nullptr) const
        {
            CalculatePassengerOffset(x, y, z, o, GetPositionX(), GetPositionY(), GetPositionZ(), GetOrientation());
        }

        void CalculatePassengerOrientation(float& o) const;

        static void CalculatePassengerPosition(float& x, float& y, float& z, float* o, float transX, float transY, float transZ, float transO);
        static void CalculatePassengerOffset(float& x, float& y, float& z, float* o, float transX, float transY, float transZ, float transO);

        uint32 GetPathProgress() const { return m_pathProgress; }

        /// Position and path progress of the transport at the current map time, computed without moving it
        virtual void GetCurrentPathState(Position& pos, uint32& pathProgress) const
        {
            pos = Position(GetPositionX(), GetPositionY(), GetPositionZ(), GetOrientation());
            pathProgress = GetPathProgress();
        }

        void SetGoState(GOState state) override;

        virtual void SpawnPassengers() {}
        virtual void SpawnPassengersIfDespawned() {}
        virtual void DespawnPassengers() {}

        virtual bool IsCrossMapTransport() const = 0;
    protected:
        void UpdatePassengerPositions(PassengerSet& passengers);

        PassengerSet m_passengers;
        PassengerSet::iterator m_passengerTeleportIterator;

        uint32 m_pathProgress; // for MO transport its full time since start for normal time in cycle
        uint32 m_movementStarted;
        bool m_stopped;
        std::set<ObjectGuid> m_staticPassengers;
};

class ElevatorTransport : public GenericTransport
{
    public:
        bool Create(uint32 dbGuid, uint32 guidlow, uint32 name_id, Map* map, uint32 phaseMask, float x, float y, float z, float ang,
            const QuaternionData& rotation = QuaternionData(0, 0, 0, 0), uint8 animprogress = GO_ANIMPROGRESS_DEFAULT, GOState go_state = GO_STATE_READY) override;
        void Update(const uint32 diff) override;

        void SetGoState(GOState state) override;

        bool IsCrossMapTransport() const override { return false; }

        void GetCurrentPathState(Position& pos, uint32& pathProgress) const override;
    private:
        struct PathPoint
        {
            TransportAnimationEntry const* node = nullptr;  // last animation node passed
            Position pos;                                   // world position and orientation
            bool hasRotation = false;
            QuaternionData rotation;                        // local rotation, when the animation has one
        };

        uint32 GetPathProgressAt(uint32 msTime, bool& reachedStop) const;
        bool GetPathPoint(uint32 pathProgress, PathPoint& point) const;

        TransportAnimation const* m_animationInfo;
        uint32 m_currentSeg;
        bool m_eventTriggered;
};

class Transport : public GenericTransport
{
    public:
        explicit Transport(TransportTemplate const& transportTemplate);

        static bool IsSpawnedByDefault(uint32 entry, Team team);
        static void LoadTransport(TransportTemplate const& transportTemplate, Map* map, bool spawnOnDemand = false);
        bool Create(uint32 counter, uint32 entry, uint32 mapid, float x, float y, float z, float ang, uint8 animprogress, uint16 dynamicHighValue);
        void Update(const uint32 diff) override;

        uint32 GetPeriod() const { return m_period; }
        void SetPeriod(uint32 period) { m_period = period; }

        KeyFrameVec const& GetKeyFrames() const { return m_transportTemplate.keyFrames; }

        void SpawnPassengers() override;
        void SpawnPassengersIfDespawned() override;
        void DespawnPassengers() override;
        void RemoveFromWorld() override;

        bool IsCrossMapTransport() const override;
    private:
        void TeleportTransport(uint32 newMapid, float x, float y, float z, float o);
        void UpdateForMap(Map const* targetMap, bool newMap);
        void DoEventIfAny(TaxiPathNodeEntry const& node, bool departure);
        void MoveToNextWayPoint();                          // move m_next/m_cur to next points
        float CalculateSegmentPos(float perc);

        bool IsMoving() const { return m_isMoving; }
        void SetMoving(bool val) { m_isMoving = val; }

        ShortTimeTracker m_positionChangeTimer;
        ShortTimeTracker m_dynamicChangeTimer;
        bool m_isMoving;

        KeyFrameVec::const_iterator m_currentFrame;
        KeyFrameVec::const_iterator m_nextFrame;
        uint32 m_pathTime;

        uint32 m_period;
        int32 m_lastStopIndex;

        TransportTemplate const& m_transportTemplate;
};
#endif
